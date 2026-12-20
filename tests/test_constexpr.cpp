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

SUITE_BEGIN("constexpr_checks")

CONSTEXPR_TEST("stateless constexpr arithmetic and C++23 vector/string", "[constexpr]", [] {
    EXPECT(sample::add(10, 32) == 42);
    EXPECT_EQ(compile_time_sum(5), 15);
    EXPECT_EQ(sample::factorial(4), 24);
    EXPECT_THAT(sample::add(4, 5), mtest::all_of(mtest::gt(0), mtest::lt(10)));

    std::vector<int> vec{1, 2, 3, 4};
    vec.push_back(5);
    EXPECT_EQ(vec.size(), 5uz);

    std::string text = "mtest";
    text += "-c++23";
    EXPECT(text == "mtest-c++23");
});

TEST("constexpr-capable assertions inside normal test case") {
    EXPECT(sample::add(1, 2) == 3);
    EXPECT(sample::Point{1, 2} == sample::Point{1, 2});
}

SUITE_END()

namespace {

const mtest::Tests g_constexpr_module_tests = [] {
    mtest::constexpr_test("pure module constexpr_test lambda", "[constexpr]", [] {
        mtest::expect_eq(sample::add(7, 8), 15);
        mtest::expect(mtest::type_name<double>() == "double");
        mtest::expect(sample::add(3, 4), mtest::eq(7));
    });
};

} // namespace
