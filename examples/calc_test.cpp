import mtest;
import calc;
import std;

using namespace mtest;

const Suite calc_example("calc_example", [] {
    constexpr_test("multiply works at compile time", [] {
        expect_eq(calc::multiply(6, 7), 42);
    });

    test("parse_positive validates input", "[example][parser]", [] {
        expect_eq(calc::parse_positive("128"), 128);
        expect(calc::parse_positive("9"), all_of(gt(0), lt(10)));
        expect_throws<std::invalid_argument>([] { (void)calc::parse_positive("-4"); });
    });
});
