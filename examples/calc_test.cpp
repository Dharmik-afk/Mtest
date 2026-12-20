import mtest;
import calc;
import std;

#include <mtest/macros.hpp>

MTEST_SUITE_BEGIN("calc_example")

MTEST_CONSTEXPR_TEST("multiply works at compile time", []() constexpr {
    MTEST_CONSTEXPR_EXPECT_EQ(calc::multiply(6, 7), 42);
});

MTEST_CASE("parse_positive validates input", "[example][parser]") {
    MTEST_EXPECT_EQ(calc::parse_positive("128"), 128);
    MTEST_EXPECT_THAT(calc::parse_positive("9"), mtest::all_of(mtest::gt(0), mtest::lt(10)));
    MTEST_EXPECT_THROWS(calc::parse_positive("-4"), std::invalid_argument);
}

MTEST_SUITE_END()
