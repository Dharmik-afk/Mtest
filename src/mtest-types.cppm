export module mtest:types;

import std;

export namespace mtest {

using source_location = std::source_location;
using string_view = std::string_view;
using size_t = std::size_t;

enum class test_status {
    passed,
    failed,
    skipped,
};

enum class failure_kind {
    expectation,
    requirement,
    unexpected_exception,
    missing_exception,
    custom,
};

enum class reporter_kind {
    console,
    json,
    junit,
    tap,
};

enum class color_mode {
    auto_detect,
    always,
    never,
};

// Control-flow signals do not derive from std::exception so user expect_throws<std::exception>
// handlers cannot accidentally intercept REQUIRE or SKIP unwinds.
struct abort_test_exception {};

struct skip_test_exception {
    std::string reason;
};

struct assertion_failure {
    std::string message;
    std::string expression;
    std::string expanded;
    source_location location{};
    failure_kind kind{failure_kind::expectation};
};

struct test_options {
    std::vector<std::string> tags;
    bool skip{false};
    std::string skip_reason;
    bool is_constexpr{false};
};

struct suite_options {
    std::vector<std::string> tags;
    bool skip{false};
    std::string skip_reason;
};

struct test_metadata {
    std::string id;
    std::string name;
    std::string suite;
    std::vector<std::string> tags;
    source_location location{};
    bool is_skipped{false};
    std::string skip_reason;
    bool is_constexpr{false};
};

struct test_result {
    test_metadata metadata;
    test_status status{test_status::passed};
    std::chrono::nanoseconds duration{};
    std::size_t assertions_passed{0};
    std::size_t assertions_failed{0};
    std::vector<assertion_failure> failures;
    std::vector<std::string> logs;
};

struct run_summary {
    std::size_t total{0};
    std::size_t passed{0};
    std::size_t failed{0};
    std::size_t skipped{0};
    std::size_t assertions_passed{0};
    std::size_t assertions_failed{0};
    std::chrono::nanoseconds duration{};
};

struct run_options {
    std::string filter;
    std::string exact;
    std::vector<std::string> include_tags;
    std::vector<std::string> exclude_tags;
    reporter_kind reporter{reporter_kind::console};
    std::string output_path;
    color_mode color{color_mode::auto_detect};
    bool list_tests{false};
    bool list_tests_json{false};
    bool list_suites{false};
    bool shuffle{false};
    std::uint64_t seed{0};
    bool has_seed{false};
    bool fail_fast{false};
    bool ctest_skip_exit{false};
    bool verbose{false};
    bool quiet{false};
    bool show_help{false};
    bool show_version{false};
};

} // namespace mtest
