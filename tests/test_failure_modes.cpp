import mtest;
import std;

#include <mtest/macros.hpp>

SUITE_BEGIN("failure_modes")

TEST("expect_failure_continues", "[fail]") {
    EXPECT(2 == 3);
    EXPECT_EQ(4, 5);
}

TEST("require_aborts_early", "[fail]") {
    REQUIRE(1 == 2);
    FAIL("must not reach after require");
}

TEST("missing_exception_fails", "[fail]") {
    EXPECT_THROWS((void)1, std::runtime_error);
}

TEST("uncaught_exception_fails", "[fail]") {
    throw std::runtime_error("boom");
}

TEST("only_skipped", "[skip_only]") {
    SKIP("intentionally skipped");
}

TEST("abort_crash", "[crash]") {
    std::abort();
}

SUITE_END()

int main(int argc, char** argv) {
    return mtest::run_all(argc, argv);
}
