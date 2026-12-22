module mtest;

import std;
import :platform;

namespace mtest {

namespace {

void observe_section_change(std::string_view test_id, std::string_view section_path) noexcept {
    detail::platform::set_active_crash_context(test_id, section_path);
}

struct CrashHandlerGuard {
    CrashHandlerGuard() noexcept {
        detail::g_section_observer = &observe_section_change;
        detail::platform::install_crash_handlers();
    }
    ~CrashHandlerGuard() {
        detail::platform::clear_active_crash_context();
        detail::platform::uninstall_crash_handlers();
        detail::g_section_observer = nullptr;
    }
    CrashHandlerGuard(const CrashHandlerGuard&) = delete;
    CrashHandlerGuard& operator=(const CrashHandlerGuard&) = delete;
};

bool glob_match(std::string_view pattern, std::string_view text) noexcept {
    std::size_t pi = 0;
    std::size_t ti = 0;
    std::size_t star_p = std::string_view::npos;
    std::size_t star_t = 0;

    while (ti < text.size()) {
        if (pi < pattern.size() && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            ++pi;
            ++ti;
        } else if (pi < pattern.size() && pattern[pi] == '*') {
            star_p = pi++;
            star_t = ti;
        } else if (star_p != std::string_view::npos) {
            pi = star_p + 1;
            ti = ++star_t;
        } else {
            return false;
        }
    }
    while (pi < pattern.size() && pattern[pi] == '*') {
        ++pi;
    }
    return pi == pattern.size();
}

bool matches_filter(const TestMetadata& meta, const RunOptions& opts) {
    if (!opts.exact.empty()) {
        return meta.id == opts.exact;
    }

    if (!opts.filter.empty()) {
        const bool has_wild = opts.filter.find('*') != std::string_view::npos ||
                              opts.filter.find('?') != std::string_view::npos;
        const bool matched = has_wild
            ? (glob_match(opts.filter, meta.id) || glob_match(opts.filter, meta.name))
            : (meta.id.find(opts.filter) != std::string_view::npos);
        if (!matched) {
            return false;
        }
    }

    for (const auto& inc : opts.include_tags) {
        if (std::ranges::find(meta.tags, inc) == meta.tags.end()) {
            return false;
        }
    }

    for (const auto& exc : opts.exclude_tags) {
        if (std::ranges::find(meta.tags, exc) != meta.tags.end()) {
            return false;
        }
    }

    return true;
}

void print_help(std::ostream& out, std::string_view prog) {
    out << "Usage: " << prog << " [options]\n\n"
        << "Options:\n"
        << "  --help                   Show this help message\n"
        << "  --version                Show mtest version\n"
        << "  --list-tests             List matching test IDs\n"
        << "  --list-tests-json        List matching tests as JSON (used by CMake)\n"
        << "  --list-suites            List unique suite names\n"
        << "  --filter=<pattern>       Filter tests by substring or glob (*, ?)\n"
        << "  --exact=<id>             Run only the test matching exact ID\n"
        << "  --tag=<tag>              Include tests having <tag> (repeatable)\n"
        << "  --exclude-tag=<tag>      Exclude tests having <tag> (repeatable)\n"
        << "  --reporter=<kind>        Reporter: console | json | junit | tap\n"
        << "  --output=<path>          Write report output to <path>\n"
        << "  --color=<mode>           Color output: auto | always | never\n"
        << "  --shuffle                Shuffle test execution order\n"
        << "  --seed=<u64>             Shuffle seed (implies --shuffle)\n"
        << "  --fail-fast              Stop after first failing test\n"
        << "  --ctest-skip-exit        Exit with 77 when all executed tests are skipped\n"
        << "  -v, --verbose            Print test start lines\n"
        << "  -q, --quiet              Only print failures\n";
}

std::vector<std::size_t> collect_suite_chain(const detail::Registry& reg, std::optional<std::size_t> leaf_idx) {
    std::vector<std::size_t> chain;
    auto cur = leaf_idx;
    while (cur.has_value()) {
        chain.push_back(*cur);
        cur = reg.get_suite(*cur).parent_index;
    }
    std::ranges::reverse(chain);
    return chain;
}

enum class HookOutcome {
    ok,
    skipped,
    failed,
};

HookOutcome run_hooks(
    std::span<const detail::UniqueTask> hooks,
    std::string_view phase,
    TestResult& result,
    SourceLocation loc,
    bool allow_skip) {
    for (const auto& hook : hooks) {
        try {
            hook();
        } catch (const SkipTestException& sk) {
            if (allow_skip) {
                result.status = TestStatus::skipped;
                if (!sk.reason.empty()) {
                    result.metadata.skip_reason = sk.reason;
                }
                return HookOutcome::skipped;
            }
            result.status = TestStatus::failed;
            ++result.assertions_failed;
            result.failures.push_back(AssertionFailure{
                .message = std::string{"Unexpected skip in "} + std::string{phase},
                .expression = std::string{phase},
                .expanded = sk.reason,
                .location = loc,
                .kind = FailureKind::unexpected_exception,
            });
            return HookOutcome::failed;
        } catch (const AbortTestException&) {
            result.status = TestStatus::failed;
            return HookOutcome::failed;
        } catch (const std::exception& ex) {
            result.status = TestStatus::failed;
            ++result.assertions_failed;
            result.failures.push_back(AssertionFailure{
                .message = std::string{"Unhandled std::exception in "} + std::string{phase} + ": " + ex.what(),
                .expression = std::string{phase},
                .expanded = ex.what(),
                .location = loc,
                .kind = FailureKind::unexpected_exception,
            });
            return HookOutcome::failed;
        } catch (...) {
            result.status = TestStatus::failed;
            ++result.assertions_failed;
            result.failures.push_back(AssertionFailure{
                .message = std::string{"Unhandled unknown exception in "} + std::string{phase},
                .expression = std::string{phase},
                .expanded = "unknown exception",
                .location = loc,
                .kind = FailureKind::unexpected_exception,
            });
            return HookOutcome::failed;
        }
    }
    return result.status == TestStatus::failed ? HookOutcome::failed : HookOutcome::ok;
}

// Single-test execution seam kept cleanly factored for future fork()/waitpid() isolation.
TestResult run_single_test(
    const detail::TestEntry& entry,
    const detail::Registry& reg,
    std::span<const std::size_t> suite_chain) {
    TestResult result;
    result.metadata = entry.metadata;

    if (entry.metadata.is_skipped) {
        result.status = TestStatus::skipped;
        return result;
    }

    const auto start = std::chrono::steady_clock::now();
    detail::platform::set_active_crash_context(entry.metadata.id, {});

    {
        detail::TestContext ctx{&result, entry.metadata.id};
        detail::ActiveContextScope scope{&ctx};

        bool keep_running = true;
        while (keep_running) {
            ctx.begin_pass();
            bool setup_ok = true;

            for (const std::size_t sidx : suite_chain) {
                const auto outcome = run_hooks(
                    reg.get_suite(sidx).before_each,
                    "before_each",
                    result,
                    entry.metadata.location,
                    true);
                if (outcome != HookOutcome::ok) {
                    setup_ok = false;
                    keep_running = false;
                    break;
                }
            }

            if (setup_ok) {
                try {
                    entry.fn();
                } catch (const AbortTestException&) {
                    result.status = TestStatus::failed;
                    keep_running = false;
                } catch (const SkipTestException& sk) {
                    if (result.failures.empty()) {
                        result.status = TestStatus::skipped;
                        if (!sk.reason.empty()) {
                            result.metadata.skip_reason = sk.reason;
                        }
                    }
                    keep_running = false;
                } catch (const std::exception& ex) {
                    result.status = TestStatus::failed;
                    ++result.assertions_failed;
                    result.failures.push_back(AssertionFailure{
                        .message = std::string{"Unhandled std::exception: "} + ex.what(),
                        .expression = "test body",
                        .expanded = ex.what(),
                        .location = entry.metadata.location,
                        .kind = FailureKind::unexpected_exception,
                    });
                    keep_running = false;
                } catch (...) {
                    result.status = TestStatus::failed;
                    ++result.assertions_failed;
                    result.failures.push_back(AssertionFailure{
                        .message = "Unhandled unknown exception",
                        .expression = "test body",
                        .expanded = "unknown exception",
                        .location = entry.metadata.location,
                        .kind = FailureKind::unexpected_exception,
                    });
                    keep_running = false;
                }
            }

            if (result.status != TestStatus::skipped) {
                for (auto it = suite_chain.rbegin(); it != suite_chain.rend(); ++it) {
                    const auto outcome = run_hooks(
                        reg.get_suite(*it).after_each,
                        "after_each",
                        result,
                        entry.metadata.location,
                        false);
                    if (outcome == HookOutcome::failed) {
                        keep_running = false;
                    }
                }
            }

            const bool more_sections = ctx.end_pass();
            if (keep_running) {
                keep_running = more_sections;
            }
        }
    }

    detail::platform::clear_active_crash_context();
    result.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start);
    if (!result.failures.empty()) {
        result.status = TestStatus::failed;
    }
    return result;
}

} // namespace

std::expected<RunOptions, std::string> parse_args(int argc, char** argv) {
    RunOptions opts;

    const auto read_value = [&](int& idx, std::string_view flag, std::string_view& out_val) -> bool {
        if (const auto eq = flag.find('='); eq != std::string_view::npos) {
            out_val = flag.substr(eq + 1);
            return true;
        }
        if (idx + 1 < argc) {
            out_val = argv[++idx];
            return true;
        }
        return false;
    };

    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            opts.show_help = true;
        } else if (arg == "--version") {
            opts.show_version = true;
        } else if (arg == "--list-tests") {
            opts.list_tests = true;
        } else if (arg == "--list-tests-json") {
            opts.list_tests_json = true;
        } else if (arg == "--list-suites") {
            opts.list_suites = true;
        } else if (arg == "--verbose" || arg == "-v") {
            opts.verbose = true;
        } else if (arg == "--quiet" || arg == "-q") {
            opts.quiet = true;
        } else if (arg == "--ctest-skip-exit") {
            opts.ctest_skip_exit = true;
        } else if (arg == "--shuffle") {
            opts.shuffle = true;
        } else if (arg == "--fail-fast") {
            opts.fail_fast = true;
        } else if (arg == "--filter" || arg.starts_with("--filter=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --filter");
            }
            opts.filter = std::string{val};
        } else if (arg == "--exact" || arg.starts_with("--exact=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --exact");
            }
            opts.exact = std::string{val};
        } else if (arg == "--tag" || arg.starts_with("--tag=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --tag");
            }
            opts.include_tags.emplace_back(val);
        } else if (arg == "--exclude-tag" || arg.starts_with("--exclude-tag=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --exclude-tag");
            }
            opts.exclude_tags.emplace_back(val);
        } else if (arg == "--reporter" || arg.starts_with("--reporter=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --reporter");
            }
            if (val == "console") {
                opts.reporter = ReporterKind::console;
            } else if (val == "json") {
                opts.reporter = ReporterKind::json;
            } else if (val == "junit") {
                opts.reporter = ReporterKind::junit;
            } else if (val == "tap") {
                opts.reporter = ReporterKind::tap;
            } else {
                return std::unexpected(std::string{"Invalid --reporter: "} + std::string{val});
            }
        } else if (arg == "--output" || arg.starts_with("--output=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --output");
            }
            opts.output_path = std::string{val};
        } else if (arg == "--seed" || arg.starts_with("--seed=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --seed");
            }
            std::uint64_t parsed_seed = 0;
            const auto [ptr, ec] = std::from_chars(val.data(), val.data() + val.size(), parsed_seed);
            if (ec != std::errc{} || ptr != val.data() + val.size()) {
                return std::unexpected(std::string{"Invalid --seed value: "} + std::string{val});
            }
            opts.seed = parsed_seed;
            opts.has_seed = true;
            opts.shuffle = true;
        } else if (arg == "--color" || arg.starts_with("--color=")) {
            std::string_view val;
            if (!read_value(i, arg, val)) {
                return std::unexpected("Missing value for --color");
            }
            if (val == "auto") {
                opts.color = ColorMode::auto_detect;
            } else if (val == "always") {
                opts.color = ColorMode::always;
            } else if (val == "never") {
                opts.color = ColorMode::never;
            } else {
                return std::unexpected(std::string{"Invalid --color mode: "} + std::string{val});
            }
        } else {
            return std::unexpected(std::string{"Unknown option: "} + std::string{arg});
        }
    }

    return opts;
}

int run_all(const RunOptions& opts) {
    if (opts.show_help) {
        print_help(std::cout, "mtest");
        return 0;
    }
    if (opts.show_version) {
        std::cout << "mtest " << version_string << "\n";
        return 0;
    }

    const auto& reg = detail::Registry::instance();
    const auto all_tests = reg.tests();

    std::vector<const detail::TestEntry*> selected;
    std::vector<TestMetadata> selected_meta;
    selected.reserve(all_tests.size());
    selected_meta.reserve(all_tests.size());

    for (const auto& entry : all_tests) {
        if (matches_filter(entry.metadata, opts)) {
            selected.push_back(&entry);
            selected_meta.push_back(entry.metadata);
        }
    }

    if (opts.list_tests_json) {
        detail::emit_test_list_json(std::cout, selected_meta);
        return 0;
    }
    if (opts.list_tests) {
        detail::emit_test_list_text(std::cout, selected_meta);
        return 0;
    }
    if (opts.list_suites) {
        detail::emit_suite_list_text(std::cout, selected_meta);
        return 0;
    }

    if (opts.shuffle && selected.size() > 1) {
        const std::uint64_t seed = opts.has_seed ? opts.seed : std::random_device{}();
        std::mt19937_64 rng{seed};
        std::ranges::shuffle(selected, rng);
    }

    std::ofstream file_stream;
    bool output_to_file = false;
    std::ostream* report_stream = &std::cout;
    if (!opts.output_path.empty()) {
        file_stream.open(opts.output_path, std::ios::out | std::ios::trunc);
        if (!file_stream.is_open()) {
            std::cerr << "mtest error: cannot open output file '" << opts.output_path << "'\n";
            return 2;
        }
        output_to_file = true;
        report_stream = &file_stream;
    }

    CrashHandlerGuard crash_guard;

    std::unordered_map<std::size_t, std::size_t> suite_remaining_active;
    std::unordered_map<std::size_t, bool> suite_started;
    std::unordered_map<std::size_t, std::string> suite_before_all_error;

    for (const auto* entry : selected) {
        if (!entry->metadata.is_skipped) {
            for (const std::size_t sidx : collect_suite_chain(reg, entry->suite_index)) {
                ++suite_remaining_active[sidx];
            }
        }
    }

    auto rep = detail::make_reporter(opts, *report_stream, output_to_file);
    RunSummary summary;
    summary.total = selected.size();

    const auto run_start = std::chrono::steady_clock::now();
    rep->on_run_start(opts, selected.size());

    for (const auto* entry : selected) {
        rep->on_test_start(entry->metadata);

        const auto suite_chain = collect_suite_chain(reg, entry->suite_index);

        TestResult res;
        res.metadata = entry->metadata;
        std::optional<std::string> ancestor_before_all_err;

        if (!suite_chain.empty() && !entry->metadata.is_skipped) {
            for (const std::size_t sidx : suite_chain) {
                if (!suite_started[sidx]) {
                    suite_started[sidx] = true;
                    const auto& hooks = reg.get_suite(sidx).before_all;
                    if (!hooks.empty()) {
                        detail::TestContext hook_ctx{&res, entry->metadata.id};
                        detail::ActiveContextScope hook_scope{&hook_ctx};
                        if (run_hooks(hooks, "before_all", res, entry->metadata.location, false) == HookOutcome::failed) {
                            suite_before_all_error[sidx] = res.failures.empty()
                                ? std::string{"before_all failed requirement"}
                                : res.failures.back().message;
                        }
                    }
                }
                if (!ancestor_before_all_err.has_value() && suite_before_all_error.contains(sidx)) {
                    ancestor_before_all_err = suite_before_all_error.at(sidx);
                }
            }
        }

        if (ancestor_before_all_err.has_value()) {
            if (res.failures.empty()) {
                res.status = TestStatus::failed;
                ++res.assertions_failed;
                res.failures.push_back(AssertionFailure{
                    .message = *ancestor_before_all_err,
                    .expression = "before_all",
                    .expanded = *ancestor_before_all_err,
                    .location = entry->metadata.location,
                    .kind = FailureKind::unexpected_exception,
                });
            }
        } else {
            const std::size_t pre_passed = res.assertions_passed;
            auto pre_logs = std::move(res.logs);
            res = run_single_test(*entry, reg, suite_chain);
            res.assertions_passed += pre_passed;
            if (!pre_logs.empty()) {
                pre_logs.insert(pre_logs.end(), std::make_move_iterator(res.logs.begin()), std::make_move_iterator(res.logs.end()));
                res.logs = std::move(pre_logs);
            }
        }

        if (!suite_chain.empty() && !entry->metadata.is_skipped) {
            for (auto it = suite_chain.rbegin(); it != suite_chain.rend(); ++it) {
                const std::size_t sidx = *it;
                auto& rem = suite_remaining_active[sidx];
                if (rem > 0) {
                    --rem;
                }
                const auto& hooks = reg.get_suite(sidx).after_all;
                if (rem == 0 && !hooks.empty()) {
                    detail::TestContext hook_ctx{&res, entry->metadata.id};
                    detail::ActiveContextScope hook_scope{&hook_ctx};
                    (void)run_hooks(hooks, "after_all", res, entry->metadata.location, false);
                }
            }
        }

        summary.assertions_passed += res.assertions_passed;
        summary.assertions_failed += res.assertions_failed;
        switch (res.status) {
        case TestStatus::passed: ++summary.passed; break;
        case TestStatus::failed: ++summary.failed; break;
        case TestStatus::skipped: ++summary.skipped; break;
        }

        rep->on_test_end(res);
        if (opts.fail_fast && res.status == TestStatus::failed) {
            summary.total = summary.passed + summary.failed + summary.skipped;
            break;
        }
    }

    summary.duration = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - run_start);
    rep->on_run_end(summary);

    if (summary.failed > 0) {
        return 1;
    }
    if (opts.ctest_skip_exit && summary.total > 0 && summary.skipped == summary.total) {
        return 77;
    }
    return 0;
}

int run_all(int argc, char** argv) {
    auto parsed = parse_args(argc, argv);
    if (!parsed.has_value()) {
        std::cerr << "mtest error: " << parsed.error() << "\n";
        return 2;
    }
    return run_all(*parsed);
}

} // namespace mtest
