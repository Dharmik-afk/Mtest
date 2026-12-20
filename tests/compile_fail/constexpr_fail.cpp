import mtest;
#include <mtest/macros.hpp>

CONSTEXPR_TEST("intentional compile-time failure", [] {
    EXPECT_EQ(1 + 1, 3);
});
