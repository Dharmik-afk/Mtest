export module mtest:reporters;

import std;
import :types;

export namespace mtest {

class Reporter {
public:
    virtual ~Reporter() = default;
    virtual void on_run_start(const RunOptions& opts, std::size_t total_tests) = 0;
    virtual void on_test_start(const TestMetadata& meta) = 0;
    virtual void on_test_end(const TestResult& result) = 0;
    virtual void on_run_end(const RunSummary& summary) = 0;
};

using reporter [[deprecated("use mtest::Reporter instead")]] = Reporter;

} // namespace mtest

export namespace mtest::detail {

std::unique_ptr<Reporter> make_reporter(const RunOptions& opts, std::ostream& out, bool output_to_file);
void emit_test_list_json(std::ostream& out, std::span<const TestMetadata> tests);
void emit_test_list_text(std::ostream& out, std::span<const TestMetadata> tests);
void emit_suite_list_text(std::ostream& out, std::span<const TestMetadata> tests);

} // namespace mtest::detail
