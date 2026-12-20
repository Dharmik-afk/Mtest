import mtest;
import sample_math;
import std;

#include <mtest/macros.hpp>

// Compile-time type_name<T>() format verification across Clang and GCC.
static_assert(mtest::type_name<int>() == "int");
static_assert(mtest::type_name<int[3]>() == "int[3]");

namespace {

consteval int compile_time_sum(int n) {
    int s = 0;
    for (int i = 1; i <= n; ++i) {
        s += i;
    }
    return s;
}

} // namespace

MTEST_SUITE_BEGIN("constexpr_checks")

MTEST_CONSTEXPR_TEST("stateless constexpr arithmetic and C++23 vector/string", []() constexpr {
    MTEST_CONSTEXPR_EXPECT(sample::add(10, 32) == 42);
    MTEST_CONSTEXPR_EXPECT_EQ(compile_time_sum(5), 15);
    MTEST_CONSTEXPR_EXPECT_EQ(sample::factorial(4), 24);

    std::vector<int> vec{1, 2, 3, 4};
    vec.push_back(5);
    MTEST_CONSTEXPR_EXPECT_EQ(vec.size(), 5uz);

    std::string text = "mtest";
    text += "-c++23";
    MTEST_CONSTEXPR_EXPECT(text == "mtest-c++23");
});

MTEST_CASE("constexpr assertions inside normal test case") {
    MTEST_CONSTEXPR_EXPECT(sample::add(1, 2) == 3);
    MTEST_CONSTEXPR_EXPECT_EQ((sample::point{1, 2}), (sample::point{1, 2}));
}

MTEST_SUITE_END()

namespace {

struct nttp_registrar {
    nttp_registrar() {
        mtest::constexpr_test<[]() constexpr {
            mtest::constexpr_expect_eq(sample::add(7, 8), 15);
            mtest::constexpr_expect(mtest::type_name<double>() == "double");
        }>("nttp constexpr_test lambda");
    }
};

const nttp_registrar g_nttp_reg{};

} // namespace
