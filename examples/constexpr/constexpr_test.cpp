import mtest;
import cx_math;
import std;

using namespace mtest;

namespace {

const Suite constexpr_suite("constexpr_example", "[constexpr]", [] {
    constexpr_test("factorial and fibonacci execute at compile time", [] {
        expect_eq(cx_math::factorial(0), 1);
        expect_eq(cx_math::factorial(5), 120);
        expect_eq(cx_math::fibonacci(10), 55);
    });

    constexpr_test("Mat2 properties and compile-time type_name", "[matrix]", [] {
        constexpr cx_math::Mat2 m{4, 1, 2, 3};
        expect_eq(m.determinant(), 10);
        expect_eq(m.trace(), 7);
        expect(m == cx_math::Mat2{4, 1, 2, 3});
        expect(type_name<cx_math::Mat2>().find("Mat2") != StringView::npos);
    });

    constexpr_test("C++23 constexpr vector, string, and matchers", "[stl]", [] {
        std::vector<int> values{1, 2, 3, 4, 6};
        values.push_back(8);

        const int total = cx_math::sum_even(values);
        expect_eq(total, 20);
        expect(total, all_of(gt(10), lt(30)));

        std::string label = "mtest";
        label += "-constexpr";
        expect(label == "mtest-constexpr");
        expect_eq(label.size(), 15uz);
    });
});

} // namespace
