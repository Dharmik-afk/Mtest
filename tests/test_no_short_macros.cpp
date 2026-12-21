#define MTEST_NO_SHORT_MACROS
#include <mtest/macros.hpp>

#if defined(SUITE_BEGIN) || defined(SUITE_END) || defined(TEST) || defined(FIXTURE) || \
    defined(SECTION) || defined(BEFORE_ALL) || defined(AFTER_ALL) || \
    defined(BEFORE_EACH) || defined(AFTER_EACH) || defined(CONSTEXPR_TEST) || \
    defined(PARAMETERIZED) || defined(TYPED) || defined(EXPECT) || defined(REQUIRE) || \
    defined(EXPECT_EQ) || defined(REQUIRE_EQ) || defined(INFO) || defined(SKIP) || \
    defined(FAIL) || defined(FATAL)
    #error "MTEST_NO_SHORT_MACROS must suppress unprefixed short macros"
#endif

import mtest;
import std;

namespace {

struct PrefixedFixture {
    int value = 9;
};

} // namespace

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

MTEST_FIXTURE(PrefixedFixture, "MTEST_FIXTURE works when short macros are disabled") {
    MTEST_EXPECT_EQ(value, 9);
}

MTEST_SUITE_END()
