import mtest;
#include <mtest/macros.hpp>

MTEST_CONSTEXPR_TEST("intentional compile-time failure", []() constexpr {
    MTEST_CONSTEXPR_EXPECT_EQ(1 + 1, 3);
});
