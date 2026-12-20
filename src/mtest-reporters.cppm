export module mtest:reporters;

import std;
import :types;

export namespace mtest {

class reporter {
public:
    virtual ~reporter() = default;
    virtual void on_run_start(const run_options& opts, std::size_t total_tests) = 0;
    virtual void on_test_start(const test_metadata& meta) = 0;
    virtual void on_test_end(const test_result& result) = 0;
    virtual void on_run_end(const run_summary& summary) = 0;
};

} // namespace mtest

export namespace mtest::detail {

std::unique_ptr<reporter> make_reporter(const run_options& opts, std::ostream& out, bool output_to_file);
void emit_test_list_json(std::ostream& out, std::span<const test_metadata> tests);
void emit_test_list_text(std::ostream& out, std::span<const test_metadata> tests);
void emit_suite_list_text(std::ostream& out, std::span<const test_metadata> tests);

} // namespace mtest::detail
