module;
#include <mtest/version.hpp>
#include <mtest/macros.hpp>

export module test_gmf_module;

import mtest;

SUITE_BEGIN("gmf_module_tests")

TEST("macros work inside a named module unit GMF") {
    EXPECT(2 + 2 == 4);
    EXPECT_EQ(10 * 3, 30);
    EXPECT(7 * 6 == 42);
    EXPECT_EQ(MTEST_VERSION_MAJOR, mtest::version_major);
    EXPECT_EQ(MTEST_VERSION_STRING, mtest::version_string);
}

SUITE_END()
