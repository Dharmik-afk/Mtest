module;
#include <mtest/macros.hpp>

export module test_gmf_module;

import mtest;

MTEST_SUITE_BEGIN("gmf_module_tests")

MTEST_CASE("macros work inside a named module unit GMF") {
    MTEST_EXPECT(2 + 2 == 4);
    MTEST_EXPECT_EQ(10 * 3, 30);
    MTEST_CONSTEXPR_EXPECT(7 * 6 == 42);
}

MTEST_SUITE_END()
