#define MTEST_NO_SHORT_MACROS
#include <mtest/macros.hpp>

#if defined(SUITE_BEGIN) || defined(SUITE_END) || defined(TEST) || defined(TEST_CASE) || \
    defined(FIXTURE) || defined(SECTION) || defined(EXPECT) || defined(REQUIRE) || \
    defined(EXPECT_EQ) || defined(REQUIRE_EQ) || defined(INFO) || defined(SKIP) || defined(FAIL)
    #error "MTEST_NO_SHORT_MACROS must suppress unprefixed short macros"
#endif

import mtest;
import std;

MTEST_SUITE_BEGIN("no_short_macros", "[optout]")

MTEST_TEST("MTEST_* prefixed macros work when short macros are disabled") {
    int x = 1;
    MTEST_SECTION("branch") {
        x += 4;
        MTEST_EXPECT(x == 5);
        MTEST_REQUIRE_EQ(x, 5);
    }
    MTEST_EXPECT_THROWS(throw std::runtime_error("err"), std::runtime_error);
    MTEST_EXPECT_THROWS(throw 42);
}

MTEST_SUITE_END()
