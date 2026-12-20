module mtest;

import std;
import :platform;

namespace mtest {

namespace {

void observe_section_change(std::string_view test_id, std::string_view section_path) noexcept {
    detail::platform::set_active_crash_context(test_id, section_path);
}

struct crash_handler_guard {
    crash_handler_guard() noexcept {
        detail::g_section_observer = &observe_section_change;
        detail::platform::install_crash_handlers();
    }
    ~crash_handler_guard() {
        detail::platform::clear_active_crash_context();
        detail::platform::uninstall_crash_handlers();
        detail::g_section_observer = nullptr;
    }
    crash_handler_guard(const crash_handler_guard&) = delete;
    crash_handler_guard& operator=(const crash_handler_guard&) = delete;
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

bool matches_filter(const test_metadata& meta, const run_options& opts) {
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

// Single-test execution seam kept cleanly factored for future fork()/waitpid() isolation.
test_result run_single_test(const detail::test_entry& entry, const detail::suite_record* suite_rec) {
    test_result result;
    result.metadata = entry.metadata;

    if (entry.metadata.is_skipped) {
        result.status = test_status::skipped;
        return result;
    }

    const auto start = std::chrono::steady_clock::now();
    detail::platform::set_active_crash_context(entry.metadata.id, {});

    {
        detail::test_context ctx{&result, entry.metadata.id};
        detail::active_context_scope scope{&ctx};

        bool keep_running = true;
        while (keep_running) {
            ctx.begin_pass();
            bool setup_ok = true;

            if (suite_rec != nullptr) {
                for (const auto& hook : suite_rec->before_each) {
                    try {
                        hook();
                    } catch (const skip_test_exception& sk) {
                        result.status = test_status::skipped;
                        if (!sk.reason.empty()) {
                            result.metadata.skip_reason = sk.reason;
                        }
                        setup_ok = false;
                        keep_running = false;
                        break;
                    } catch (const abort_test_exception&) {
                        result.status = test_status::failed;
                        setup_ok = false;
                        keep_running = false;
                        break;
                    } catch (const std::exception& ex) {
                        result.status = test_status::failed;
                        ++result.assertions_failed;
                        result.failures.push_back(assertion_failure{
                            .message = std::string{"Unhandled std::exception in before_each: "} + ex.what(),
                            .expression = "before_each",
                            .expanded = ex.what(),
                            .location = entry.metadata.location,
                            .kind = failure_kind::unexpected_exception,
                        });
                        setup_ok = false;
                        keep_running = false;
                        break;
                    } catch (...) {
                        result.status = test_status::failed;
                        ++result.assertions_failed;
                        result.failures.push_back(assertion_failure{
                            .message = "Unhandled unknown exception in before_each",
                            .expression = "before_each",
                            .expanded = "unknown exception",
                            .location = entry.metadata.location,
                            .kind = failure_kind::unexpected_exception,
                        });
                        setup_ok = false;
                        keep_running = false;
                        break;
                    }
                }
            }

            if (setup_ok) {
                try {
                    entry.fn();
                } catch (const abort_test_exception&) {
                    result.status = test_status::failed;
                    keep_running = false;
                } catch (const skip_test_exception& sk) {
                    if (result.failures.empty()) {
                        result.status = test_status::skipped;
                        if (!sk.reason.empty()) {
                            result.metadata.skip_reason = sk.reason;
                        }
                    }
                    keep_running = false;
                } catch (const std::exception& ex) {
                    result.status = test_status::failed;
                    ++result.assertions_failed;
                    result.failures.push_back(assertion_failure{
                        .message = std::string{"Unhandled std::exception: "} + ex.what(),
                        .expression = "test body",
                        .expanded = ex.what(),
                        .location = entry.metadata.location,
                        .kind = failure_kind::unexpected_exception,
                    });
                    keep_running = false;
                } catch (...) {
                    result.status = test_status::failed;
                    ++result.assertions_failed;
                    result.failures.push_back(assertion_failure{
                        .message = "Unhandled unknown exception",
                        .expression = "test body",
                        .expanded = "unknown exception",
                        .location = entry.metadata.location,
                        .kind = failure_kind::unexpected_exception,
                    });
                    keep_running = false;
                }
            }

            if (suite_rec != nullptr && result.status != test_status::skipped) {
                for (const auto& hook : suite_rec->after_each) {
                    try {
                        hook();
                    } catch (const abort_test_exception&) {
                        result.status = test_status::failed;
                        keep_running = false;
                    } catch (const std::exception& ex) {
                        result.status = test_status::failed;
                        ++result.assertions_failed;
                        result.failures.push_back(assertion_failure{
                            .message = std::string{"Unhandled std::exception in after_each: "} + ex.what(),
                            .expression = "after_each",
                            .expanded = ex.what(),
                            .location = entry.metadata.location,
                            .kind = failure_kind::unexpected_exception,
                        });
                        keep_running = false;
                    } catch (...) {
                        result.status = test_status::failed;
                        ++result.assertions_failed;
                        result.failures.push_back(assertion_failure{
                            .message = "Unhandled unknown exception in after_each",
                            .expression = "after_each",
                            .expanded = "unknown exception",
                            .location = entry.metadata.location,
                            .kind = failure_kind::unexpected_exception,
                        });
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
        result.status = test_status::failed;
    }
    return result;
}

} // namespace

std::expected<run_options, std::string> parse_args(int argc, char** argv) {
    run_options opts;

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
                opts.reporter = reporter_kind::console;
            } else if (val == "json") {
                opts.reporter = reporter_kind::json;
            } else if (val == "junit") {
                opts.reporter = reporter_kind::junit;
            } else if (val == "tap") {
                opts.reporter = reporter_kind::tap;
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
                opts.color = color_mode::auto_detect;
            } else if (val == "always") {
                opts.color = color_mode::always;
            } else if (val == "never") {
                opts.color = color_mode::never;
            } else {
                return std::unexpected(std::string{"Invalid --color mode: "} + std::string{val});
            }
        } else {
            return std::unexpected(std::string{"Unknown option: "} + std::string{arg});
        }
    }

    return opts;
}

int run_all(const run_options& opts) {
    if (opts.show_help) {
        print_help(std::cout, "mtest");
        return 0;
    }
    if (opts.show_version) {
        std::cout << "mtest 0.1.0\n";
        return 0;
    }

    const auto& reg = detail::registry::instance();
    const auto all_tests = reg.tests();

    std::vector<const detail::test_entry*> selected;
    std::vector<test_metadata> selected_meta;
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

    crash_handler_guard crash_guard;

    std::unordered_map<std::size_t, std::size_t> suite_remaining_active;
    std::unordered_map<std::size_t, bool> suite_started;
    std::unordered_map<std::size_t, std::string> suite_before_all_error;

    for (const auto* entry : selected) {
        if (entry->suite_index.has_value() && !entry->metadata.is_skipped) {
            ++suite_remaining_active[*entry->suite_index];
        }
    }

    auto rep = detail::make_reporter(opts, *report_stream, output_to_file);
    run_summary summary;
    summary.total = selected.size();

    const auto run_start = std::chrono::steady_clock::now();
    rep->on_run_start(opts, selected.size());

    for (const auto* entry : selected) {
        rep->on_test_start(entry->metadata);

        const detail::suite_record* suite_rec = entry->suite_index.has_value()
            ? &reg.get_suite(*entry->suite_index)
            : nullptr;

        test_result res;
        res.metadata = entry->metadata;
        std::string before_all_err;

        if (suite_rec != nullptr && !entry->metadata.is_skipped) {
            const std::size_t sidx = *entry->suite_index;
            if (!suite_started[sidx]) {
                suite_started[sidx] = true;
                detail::test_context hook_ctx{&res, entry->metadata.id};
                detail::active_context_scope hook_scope{&hook_ctx};
                for (const auto& hook : suite_rec->before_all) {
                    try {
                        hook();
                    } catch (const abort_test_exception&) {
                        suite_before_all_error[sidx] = "before_all failed requirement";
                        break;
                    } catch (const std::exception& ex) {
                        suite_before_all_error[sidx] = std::string{"before_all threw: "} + ex.what();
                        break;
                    } catch (...) {
                        suite_before_all_error[sidx] = "before_all threw unknown exception";
                        break;
                    }
                }
                if (res.status == test_status::failed && !suite_before_all_error.contains(sidx)) {
                    suite_before_all_error[sidx] = "before_all assertion failed";
                }
            }
        }

        if (suite_rec != nullptr && !entry->metadata.is_skipped && suite_before_all_error.contains(*entry->suite_index)) {
            if (res.failures.empty()) {
                res.status = test_status::failed;
                ++res.assertions_failed;
                res.failures.push_back(assertion_failure{
                    .message = suite_before_all_error.at(*entry->suite_index),
                    .expression = "before_all",
                    .expanded = suite_before_all_error.at(*entry->suite_index),
                    .location = entry->metadata.location,
                    .kind = failure_kind::unexpected_exception,
                });
            }
        } else {
            res = run_single_test(*entry, suite_rec);
        }

        if (suite_rec != nullptr && !entry->metadata.is_skipped) {
            const std::size_t sidx = *entry->suite_index;
            auto& rem = suite_remaining_active[sidx];
            if (rem > 0) {
                --rem;
            }
            if (rem == 0 && !suite_rec->after_all.empty()) {
                detail::test_context hook_ctx{&res, entry->metadata.id};
                detail::active_context_scope hook_scope{&hook_ctx};
                for (const auto& hook : suite_rec->after_all) {
                    try {
                        hook();
                    } catch (const abort_test_exception&) {
                        res.status = test_status::failed;
                    } catch (const std::exception& ex) {
                        res.status = test_status::failed;
                        ++res.assertions_failed;
                        res.failures.push_back(assertion_failure{
                            .message = std::string{"after_all threw: "} + ex.what(),
                            .expression = "after_all",
                            .expanded = ex.what(),
                            .location = entry->metadata.location,
                            .kind = failure_kind::unexpected_exception,
                        });
                    } catch (...) {
                        res.status = test_status::failed;
                        ++res.assertions_failed;
                        res.failures.push_back(assertion_failure{
                            .message = "after_all threw unknown exception",
                            .expression = "after_all",
                            .expanded = "unknown exception",
                            .location = entry->metadata.location,
                            .kind = failure_kind::unexpected_exception,
                        });
                    }
                }
            }
        }

        summary.assertions_passed += res.assertions_passed;
        summary.assertions_failed += res.assertions_failed;
        switch (res.status) {
        case test_status::passed: ++summary.passed; break;
        case test_status::failed: ++summary.failed; break;
        case test_status::skipped: ++summary.skipped; break;
        }

        rep->on_test_end(res);
        if (opts.fail_fast && res.status == test_status::failed) {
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
