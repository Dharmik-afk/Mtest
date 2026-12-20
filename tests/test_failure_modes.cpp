import mtest;
import std;

#include <mtest/macros.hpp>

MTEST_SUITE_BEGIN("failure_modes")

MTEST_CASE("expect_failure_continues", "[fail]") {
    MTEST_EXPECT(2 == 3);
    MTEST_EXPECT_EQ(4, 5);
}

MTEST_CASE("require_aborts_early", "[fail]") {
    MTEST_REQUIRE(1 == 2);
    MTEST_FAIL("must not reach after require");
}

MTEST_CASE("missing_exception_fails", "[fail]") {
    MTEST_EXPECT_THROWS((void)1, std::runtime_error);
}

MTEST_CASE("uncaught_exception_fails", "[fail]") {
    throw std::runtime_error("boom");
}

MTEST_CASE("only_skipped", "[skip_only]") {
    MTEST_SKIP("intentionally skipped");
}

MTEST_CASE("abort_crash", "[crash]") {
    std::abort();
}

MTEST_SUITE_END()

int main(int argc, char** argv) {
    return mtest::run_all(argc, argv);
}
