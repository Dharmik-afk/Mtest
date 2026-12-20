import mtest;
import sample_math;
import std;

#include <mtest/macros.hpp>

using NumericList = mtest::TypeList<int, long, float, double>;

SUITE_BEGIN("parameterized_and_typed")

PARAMETERIZED("variadic homogeneous values", int n, 1, 2, 3, 5, 8) {
    EXPECT(n > 0);
    EXPECT_EQ(sample::add(n, n), 2 * n);
}

PARAMETERIZED("range container values", const auto& pt, (std::array{sample::Point{1, 2}, sample::Point{3, 4}})) {
    EXPECT_GT(pt.y, pt.x);
}

PARAMETERIZED("heterogeneous parameter values", const auto& val, 42, 3.5, std::string_view{"ok"}) {
    EXPECT(!mtest::stringify(val).empty());
}

TYPED("default constructible zero", T, int, unsigned, long, double) {
    const T zero{};
    EXPECT_EQ(zero, T{0});
}

TYPED("arithmetic TypeList alias", T, NumericList) {
    EXPECT(std::is_arithmetic_v<T>);
}

SUITE_END()

namespace {

const mtest::Tests g_param_api_tests = [] {
    mtest::parameterized("pure module initializer_list params", "[param]", {1, 2, 3, 5}, [](int n) {
        mtest::expect_gt(n, 0);
    });

    mtest::parameterized(
        "pure module tuple-unpacked params",
        {std::tuple{1, 2, 3}, std::tuple{10, -4, 6}, std::tuple{0, 0, 0}},
        [](int a, int b, int sum) {
            mtest::expect_eq(sample::add(a, b), sum);
        });

    mtest::typed<std::string, std::vector<int>>("pure module typed default empty", []<typename T>() {
        T container{};
        mtest::expect(container.empty());
    });

    mtest::typed<NumericList>("pure module typed from TypeList", "[param]", []<typename T>() {
        mtest::expect(std::is_arithmetic_v<T>);
    });
};

} // namespace
