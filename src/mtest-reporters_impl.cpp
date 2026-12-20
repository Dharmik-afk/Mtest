module mtest;

import std;
import :platform;

namespace mtest::detail {

namespace {

bool resolve_color(color_mode mode, bool output_to_file) noexcept {
    if (mode == color_mode::always) {
        return true;
    }
    if (mode == color_mode::never || output_to_file) {
        return false;
    }
    if (platform::has_non_empty_env("NO_COLOR") || platform::term_is_dumb()) {
        return false;
    }
    return platform::stdout_is_tty();
}

std::string_view status_to_string(test_status status) noexcept {
    switch (status) {
    case test_status::passed: return "passed";
    case test_status::failed: return "failed";
    case test_status::skipped: return "skipped";
    }
    return "unknown";
}

std::string_view failure_kind_to_string(failure_kind kind) noexcept {
    switch (kind) {
    case failure_kind::expectation: return "expectation";
    case failure_kind::requirement: return "requirement";
    case failure_kind::unexpected_exception: return "unexpected_exception";
    case failure_kind::missing_exception: return "missing_exception";
    case failure_kind::custom: return "custom";
    }
    return "unknown";
}

std::string format_iso8601_utc(std::chrono::system_clock::time_point tp) {
    const auto secs = std::chrono::floor<std::chrono::seconds>(tp);
    const auto days = std::chrono::floor<std::chrono::days>(secs);
    const std::chrono::year_month_day ymd{days};
    const std::chrono::hh_mm_ss hms{secs - days};
    return std::format(
        "{:04d}-{:02d}-{:02d}T{:02d}:{:02d}:{:02d}Z",
        static_cast<int>(ymd.year()),
        static_cast<unsigned>(ymd.month()),
        static_cast<unsigned>(ymd.day()),
        hms.hours().count(),
        hms.minutes().count(),
        hms.seconds().count());
}

std::string format_seconds(std::chrono::nanoseconds ns) {
    const double secs = static_cast<double>(ns.count()) / 1'000'000'000.0;
    return std::format("{:.6f}", secs);
}

class console_reporter final : public reporter {
public:
    console_reporter(std::ostream& out, bool use_color, bool verbose, bool quiet)
        : out_(out), color_(use_color), verbose_(verbose), quiet_(quiet) {}

    void on_run_start(const run_options&, std::size_t total_tests) override {
        if (!quiet_) {
            out_ << style("[==========]", "\033[1;36m", color_)
                 << " Running " << total_tests << " test" << (total_tests == 1 ? "" : "s") << ".\n";
        }
    }

    void on_test_start(const test_metadata& meta) override {
        if (verbose_ && !quiet_) {
            out_ << style("[ RUN      ]", "\033[36m", color_) << " " << meta.id << "\n";
        }
    }

    void on_test_end(const test_result& result) override {
        if (result.status == test_status::passed) {
            if (!quiet_) {
                out_ << style("[       OK ]", "\033[32m", color_) << " " << result.metadata.id
                     << " (" << format_duration(result.duration) << ")\n";
            }
            return;
        }

        if (result.status == test_status::skipped) {
            if (!quiet_) {
                out_ << style("[  SKIPPED ]", "\033[33m", color_) << " " << result.metadata.id;
                if (!result.metadata.skip_reason.empty()) {
                    out_ << " - " << result.metadata.skip_reason;
                }
                out_ << "\n";
            }
            return;
        }

        out_ << style("[  FAILED  ]", "\033[1;31m", color_) << " " << result.metadata.id
             << " (" << format_duration(result.duration) << ")\n";

        for (const auto& f : result.failures) {
            out_ << "  " << style(f.location.file_name(), "\033[1m", color_)
                 << ":" << f.location.line() << ": failure\n";
            if (!f.expression.empty()) {
                out_ << "    expression : " << f.expression << "\n";
            }
            if (!f.expanded.empty()) {
                out_ << "    with value : " << style(f.expanded, "\033[31m", color_) << "\n";
            }
            if (!f.message.empty()) {
                out_ << "    message    : " << f.message << "\n";
            }
        }
        for (const auto& log : result.logs) {
            out_ << "    info       : " << log << "\n";
        }
    }

    void on_run_end(const run_summary& summary) override {
        if (!quiet_ || summary.failed > 0) {
            const std::string_view banner_color = summary.failed == 0 ? "\033[1;32m" : "\033[1;31m";
            out_ << style("[==========]", banner_color, color_)
                 << " " << summary.total << " test" << (summary.total == 1 ? "" : "s") << " ran ("
                 << format_duration(summary.duration) << " total).\n";
            out_ << style("[  PASSED  ]", "\033[32m", color_) << " " << summary.passed << " test"
                 << (summary.passed == 1 ? "" : "s")
                 << " (" << summary.assertions_passed << " assertion"
                 << (summary.assertions_passed == 1 ? "" : "s") << ").\n";
            if (summary.skipped > 0) {
                out_ << style("[  SKIPPED ]", "\033[33m", color_) << " " << summary.skipped << " test"
                     << (summary.skipped == 1 ? "" : "s") << ".\n";
            }
            if (summary.failed > 0) {
                out_ << style("[  FAILED  ]", "\033[1;31m", color_) << " " << summary.failed << " test"
                     << (summary.failed == 1 ? "" : "s")
                     << " (" << summary.assertions_failed << " assertion"
                     << (summary.assertions_failed == 1 ? "" : "s") << " failed).\n";
            }
        }
    }

private:
    std::ostream& out_;
    bool color_;
    bool verbose_;
    bool quiet_;
};

class json_reporter final : public reporter {
public:
    explicit json_reporter(std::ostream& out) : out_(out) {}

    void on_run_start(const run_options&, std::size_t) override {
        results_.clear();
    }

    void on_test_start(const test_metadata&) override {}

    void on_test_end(const test_result& result) override {
        results_.push_back(result);
    }

    void on_run_end(const run_summary& summary) override {
        out_ << "{\n";
        out_ << "  \"version\": \"0.1.0\",\n";
        out_ << "  \"summary\": {\n";
        out_ << "    \"total\": " << summary.total << ",\n";
        out_ << "    \"passed\": " << summary.passed << ",\n";
        out_ << "    \"failed\": " << summary.failed << ",\n";
        out_ << "    \"skipped\": " << summary.skipped << ",\n";
        out_ << "    \"assertions_passed\": " << summary.assertions_passed << ",\n";
        out_ << "    \"assertions_failed\": " << summary.assertions_failed << ",\n";
        out_ << "    \"duration_ns\": " << summary.duration.count() << "\n";
        out_ << "  },\n";
        out_ << "  \"tests\": [\n";
        for (std::size_t i = 0; i < results_.size(); ++i) {
            const auto& r = results_[i];
            out_ << "    {\n";
            out_ << "      \"id\": \"" << escape_json(r.metadata.id) << "\",\n";
            out_ << "      \"name\": \"" << escape_json(r.metadata.name) << "\",\n";
            out_ << "      \"suite\": \"" << escape_json(r.metadata.suite) << "\",\n";
            out_ << "      \"tags\": [";
            for (std::size_t t = 0; t < r.metadata.tags.size(); ++t) {
                if (t > 0) {
                    out_ << ", ";
                }
                out_ << "\"" << escape_json(r.metadata.tags[t]) << "\"";
            }
            out_ << "],\n";
            out_ << "      \"status\": \"" << status_to_string(r.status) << "\",\n";
            out_ << "      \"duration_ns\": " << r.duration.count() << ",\n";
            out_ << "      \"assertions_passed\": " << r.assertions_passed << ",\n";
            out_ << "      \"assertions_failed\": " << r.assertions_failed << ",\n";
            out_ << "      \"skip_reason\": \"" << escape_json(r.metadata.skip_reason) << "\",\n";
            out_ << "      \"failures\": [";
            for (std::size_t f = 0; f < r.failures.size(); ++f) {
                const auto& fail = r.failures[f];
                if (f > 0) {
                    out_ << ",";
                }
                out_ << "\n        {\n";
                out_ << "          \"kind\": \"" << failure_kind_to_string(fail.kind) << "\",\n";
                out_ << "          \"expression\": \"" << escape_json(fail.expression) << "\",\n";
                out_ << "          \"expanded\": \"" << escape_json(fail.expanded) << "\",\n";
                out_ << "          \"message\": \"" << escape_json(fail.message) << "\",\n";
                out_ << "          \"file\": \"" << escape_json(fail.location.file_name()) << "\",\n";
                out_ << "          \"line\": " << fail.location.line() << "\n";
                out_ << "        }";
            }
            if (!r.failures.empty()) {
                out_ << "\n      ";
            }
            out_ << "],\n";
            out_ << "      \"logs\": [";
            for (std::size_t l = 0; l < r.logs.size(); ++l) {
                if (l > 0) {
                    out_ << ", ";
                }
                out_ << "\"" << escape_json(r.logs[l]) << "\"";
            }
            out_ << "]\n";
            out_ << "    }" << (i + 1 < results_.size() ? "," : "") << "\n";
        }
        out_ << "  ]\n";
        out_ << "}\n";
    }

private:
    std::ostream& out_;
    std::vector<test_result> results_;
};

class junit_reporter final : public reporter {
public:
    explicit junit_reporter(std::ostream& out) : out_(out) {}

    void on_run_start(const run_options&, std::size_t) override {
        results_.clear();
        timestamp_ = format_iso8601_utc(std::chrono::system_clock::now());
    }

    void on_test_start(const test_metadata&) override {}

    void on_test_end(const test_result& result) override {
        results_.push_back(result);
    }

    void on_run_end(const run_summary& summary) override {
        std::map<std::string, std::vector<const test_result*>> grouped;
        for (const auto& r : results_) {
            const std::string key = r.metadata.suite.empty() ? std::string{"default"} : r.metadata.suite;
            grouped[key].push_back(&r);
        }

        out_ << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
        out_ << "<testsuites tests=\"" << summary.total
             << "\" failures=\"" << summary.failed
             << "\" skipped=\"" << summary.skipped
             << "\" time=\"" << format_seconds(summary.duration)
             << "\" timestamp=\"" << timestamp_ << "\">\n";

        for (const auto& [suite_name, items] : grouped) {
            std::size_t s_fail = 0;
            std::size_t s_skip = 0;
            std::chrono::nanoseconds s_dur{};
            for (const auto* r : items) {
                if (r->status == test_status::failed) {
                    ++s_fail;
                } else if (r->status == test_status::skipped) {
                    ++s_skip;
                }
                s_dur += r->duration;
            }

            out_ << "  <testsuite name=\"" << escape_xml(suite_name)
                 << "\" tests=\"" << items.size()
                 << "\" failures=\"" << s_fail
                 << "\" skipped=\"" << s_skip
                 << "\" time=\"" << format_seconds(s_dur) << "\">\n";

            for (const auto* r : items) {
                out_ << "    <testcase name=\"" << escape_xml(r->metadata.name)
                     << "\" classname=\"" << escape_xml(suite_name)
                     << "\" time=\"" << format_seconds(r->duration) << "\"";

                if (r->status == test_status::passed) {
                    out_ << "/>\n";
                    continue;
                }

                out_ << ">\n";
                if (r->status == test_status::skipped) {
                    out_ << "      <skipped message=\"" << escape_xml(r->metadata.skip_reason) << "\"/>\n";
                } else {
                    for (const auto& f : r->failures) {
                        const std::string msg = !f.message.empty()
                            ? f.message
                            : (!f.expanded.empty() ? f.expanded : f.expression);
                        out_ << "      <failure message=\"" << escape_xml(msg)
                             << "\" type=\"" << failure_kind_to_string(f.kind) << "\">";
                        out_ << escape_xml(f.location.file_name()) << ":" << f.location.line() << "\n";
                        if (!f.expression.empty()) {
                            out_ << "expression: " << escape_xml(f.expression) << "\n";
                        }
                        if (!f.expanded.empty()) {
                            out_ << "with value: " << escape_xml(f.expanded) << "\n";
                        }
                        if (!f.message.empty()) {
                            out_ << "message: " << escape_xml(f.message) << "\n";
                        }
                        out_ << "</failure>\n";
                    }
                }
                out_ << "    </testcase>\n";
            }

            out_ << "  </testsuite>\n";
        }

        out_ << "</testsuites>\n";
    }

private:
    std::ostream& out_;
    std::string timestamp_;
    std::vector<test_result> results_;
};

class tap_reporter final : public reporter {
public:
    explicit tap_reporter(std::ostream& out) : out_(out) {}

    void on_run_start(const run_options&, std::size_t total_tests) override {
        index_ = 0;
        out_ << "TAP version 14\n";
        out_ << "1.." << total_tests << "\n";
    }

    void on_test_start(const test_metadata&) override {}

    void on_test_end(const test_result& result) override {
        ++index_;
        if (result.status == test_status::passed) {
            out_ << "ok " << index_ << " - " << result.metadata.id << "\n";
            return;
        }
        if (result.status == test_status::skipped) {
            out_ << "ok " << index_ << " - " << result.metadata.id << " # SKIP";
            if (!result.metadata.skip_reason.empty()) {
                out_ << " " << result.metadata.skip_reason;
            }
            out_ << "\n";
            return;
        }

        out_ << "not ok " << index_ << " - " << result.metadata.id << "\n";
        out_ << "  ---\n";
        for (const auto& f : result.failures) {
            out_ << "  at: \"" << escape_json(f.location.file_name()) << ":" << f.location.line() << "\"\n";
            if (!f.expression.empty()) {
                out_ << "  expression: \"" << escape_json(f.expression) << "\"\n";
            }
            if (!f.expanded.empty()) {
                out_ << "  value: \"" << escape_json(f.expanded) << "\"\n";
            }
            if (!f.message.empty()) {
                out_ << "  message: \"" << escape_json(f.message) << "\"\n";
            }
        }
        out_ << "  ...\n";
    }

    void on_run_end(const run_summary&) override {}

private:
    std::ostream& out_;
    std::size_t index_{0};
};

} // namespace

std::unique_ptr<reporter> make_reporter(const run_options& opts, std::ostream& out, bool output_to_file) {
    switch (opts.reporter) {
    case reporter_kind::console: {
        const bool use_color = resolve_color(opts.color, output_to_file);
        return std::make_unique<console_reporter>(out, use_color, opts.verbose, opts.quiet);
    }
    case reporter_kind::json:
        return std::make_unique<json_reporter>(out);
    case reporter_kind::junit:
        return std::make_unique<junit_reporter>(out);
    case reporter_kind::tap:
        return std::make_unique<tap_reporter>(out);
    }
    return std::make_unique<console_reporter>(out, false, opts.verbose, opts.quiet);
}

void emit_test_list_json(std::ostream& out, std::span<const test_metadata> tests) {
    out << "[\n";
    for (std::size_t i = 0; i < tests.size(); ++i) {
        const auto& t = tests[i];
        out << "  {\n";
        out << "    \"id\": \"" << escape_json(t.id) << "\",\n";
        out << "    \"name\": \"" << escape_json(t.name) << "\",\n";
        out << "    \"suite\": \"" << escape_json(t.suite) << "\",\n";
        out << "    \"tags\": [";
        for (std::size_t j = 0; j < t.tags.size(); ++j) {
            if (j > 0) {
                out << ", ";
            }
            out << "\"" << escape_json(t.tags[j]) << "\"";
        }
        out << "],\n";
        out << "    \"file\": \"" << escape_json(t.location.file_name()) << "\",\n";
        out << "    \"line\": " << t.location.line() << ",\n";
        out << "    \"skipped\": " << (t.is_skipped ? "true" : "false") << "\n";
        out << "  }" << (i + 1 < tests.size() ? "," : "") << "\n";
    }
    out << "]\n";
}

void emit_test_list_text(std::ostream& out, std::span<const test_metadata> tests) {
    for (const auto& t : tests) {
        out << t.id;
        if (t.is_skipped) {
            out << " [skipped]";
        }
        out << "\n";
    }
}

void emit_suite_list_text(std::ostream& out, std::span<const test_metadata> tests) {
    std::set<std::string_view> suites;
    for (const auto& t : tests) {
        if (!t.suite.empty()) {
            suites.insert(t.suite);
        }
    }
    for (std::string_view s : suites) {
        out << s << "\n";
    }
}

} // namespace mtest::detail
