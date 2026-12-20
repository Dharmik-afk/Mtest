export module mtest:types;

import std;

export namespace mtest {

using SourceLocation = std::source_location;
using StringView = std::string_view;
using SizeT = std::size_t;

enum class TestStatus {
    passed,
    failed,
    skipped,
};

enum class FailureKind {
    expectation,
    requirement,
    unexpected_exception,
    missing_exception,
    custom,
};

enum class ReporterKind {
    console,
    json,
    junit,
    tap,
};

enum class ColorMode {
    auto_detect,
    always,
    never,
};

// Control-flow signals do not derive from std::exception so user expect_throws<std::exception>
// handlers cannot accidentally intercept REQUIRE or SKIP unwinds.
struct AbortTestException {};

struct SkipTestException {
    std::string reason;
};

struct AssertionFailure {
    std::string message;
    std::string expression;
    std::string expanded;
    SourceLocation location{};
    FailureKind kind{FailureKind::expectation};
};

struct TestOptions {
    std::vector<std::string> tags;
    bool skip{false};
    std::string skip_reason;
    bool is_constexpr{false};
};

struct SuiteOptions {
    std::vector<std::string> tags;
    bool skip{false};
    std::string skip_reason;
};

struct TestMetadata {
    std::string id;
    std::string name;
    std::string suite;
    std::vector<std::string> tags;
    SourceLocation location{};
    bool is_skipped{false};
    std::string skip_reason;
    bool is_constexpr{false};
};

struct TestResult {
    TestMetadata metadata;
    TestStatus status{TestStatus::passed};
    std::chrono::nanoseconds duration{};
    std::size_t assertions_passed{0};
    std::size_t assertions_failed{0};
    std::vector<AssertionFailure> failures;
    std::vector<std::string> logs;
};

struct RunSummary {
    std::size_t total{0};
    std::size_t passed{0};
    std::size_t failed{0};
    std::size_t skipped{0};
    std::size_t assertions_passed{0};
    std::size_t assertions_failed{0};
    std::chrono::nanoseconds duration{};
};

struct RunOptions {
    std::string filter;
    std::string exact;
    std::vector<std::string> include_tags;
    std::vector<std::string> exclude_tags;
    ReporterKind reporter{ReporterKind::console};
    std::string output_path;
    ColorMode color{ColorMode::auto_detect};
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

// Deprecated snake_case type aliases
using source_location [[deprecated("use mtest::SourceLocation instead")]] = SourceLocation;
using string_view [[deprecated("use mtest::StringView instead")]] = StringView;
using size_t [[deprecated("use mtest::SizeT instead")]] = SizeT;
using test_status [[deprecated("use mtest::TestStatus instead")]] = TestStatus;
using failure_kind [[deprecated("use mtest::FailureKind instead")]] = FailureKind;
using reporter_kind [[deprecated("use mtest::ReporterKind instead")]] = ReporterKind;
using color_mode [[deprecated("use mtest::ColorMode instead")]] = ColorMode;
using abort_test_exception [[deprecated("use mtest::AbortTestException instead")]] = AbortTestException;
using skip_test_exception [[deprecated("use mtest::SkipTestException instead")]] = SkipTestException;
using assertion_failure [[deprecated("use mtest::AssertionFailure instead")]] = AssertionFailure;
using test_options [[deprecated("use mtest::TestOptions instead")]] = TestOptions;
using suite_options [[deprecated("use mtest::SuiteOptions instead")]] = SuiteOptions;
using test_metadata [[deprecated("use mtest::TestMetadata instead")]] = TestMetadata;
using test_result [[deprecated("use mtest::TestResult instead")]] = TestResult;
using run_summary [[deprecated("use mtest::RunSummary instead")]] = RunSummary;
using run_options [[deprecated("use mtest::RunOptions instead")]] = RunOptions;

} // namespace mtest
