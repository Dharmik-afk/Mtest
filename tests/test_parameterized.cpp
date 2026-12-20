import mtest;
import sample_math;
import std;

#include <mtest/macros.hpp>

using numeric_list = mtest::type_list<int, long, float, double>;

MTEST_SUITE_BEGIN("parameterized_and_typed")

MTEST_PARAMETERIZED("variadic homogeneous values", int n, 1, 2, 3, 5, 8) {
    MTEST_EXPECT(n > 0);
    MTEST_EXPECT_EQ(sample::add(n, n), 2 * n);
}

MTEST_PARAMETERIZED("range container values", const auto& pt, (std::array{sample::point{1, 2}, sample::point{3, 4}})) {
    MTEST_EXPECT_GT(pt.y, pt.x);
}

MTEST_PARAMETERIZED("heterogeneous parameter values", const auto& val, 42, 3.5, std::string_view{"ok"}) {
    MTEST_EXPECT(!mtest::stringify(val).empty());
}

MTEST_TYPED("default constructible zero", T, int, unsigned, long, double) {
    const T zero{};
    MTEST_EXPECT_EQ(zero, T{0});
}

MTEST_TYPED_LIST("arithmetic type_list alias", T, numeric_list) {
    MTEST_EXPECT(std::is_arithmetic_v<T>);
}

MTEST_SUITE_END()

namespace {

struct param_api_reg {
    param_api_reg() {
        mtest::parameterized(
            "pure module tuple-unpacked params",
            std::array{std::tuple{1, 2, 3}, std::tuple{10, -4, 6}, std::tuple{0, 0, 0}},
            [](int a, int b, int sum) {
                mtest::expect_eq(sample::add(a, b), sum);
            });

        mtest::typed<std::string, std::vector<int>>("pure module typed default empty", []<typename T>() {
            T container{};
            mtest::expect(container.empty());
        });
    }
};

const param_api_reg g_param_api_reg{};

} // namespace
