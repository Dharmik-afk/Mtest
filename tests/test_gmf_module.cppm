module;
#include <mtest/macros.hpp>

export module test_gmf_module;

import mtest;

SUITE_BEGIN("gmf_module_tests")

TEST("macros work inside a named module unit GMF") {
    EXPECT(2 + 2 == 4);
    EXPECT_EQ(10 * 3, 30);
    EXPECT(7 * 6 == 42);
}

SUITE_END()
