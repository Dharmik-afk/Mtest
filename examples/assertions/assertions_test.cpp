import mtest;
import calc;
import std;

using namespace mtest;

namespace {

const Suite assertions_example("assertions_example", [] {
    test("boolean and relational assertions", "[assertions][smoke]", [] {
        const int product = calc::multiply(6, 7);
        expect(product == 42);
        expect_eq(product, 42);
        require_ne(product, 0);
        expect_lt(product, 50);
        expect_le(product, 42);
        expect_gt(product, 40);
        expect_ge(product, 42);
    });

    test("floating point tolerance with expect_near", "[assertions][math]", [] {
        const double diag = calc::hypotenuse(3.0, 4.0);
        expect_near(diag, 5.0, 1e-9);
        require_near(calc::hypotenuse(1.0, 1.0), 1.41421356, 1e-6);
    });

    test("exception and no-throw assertions", "[assertions][exceptions]", [] {
        expect_eq(calc::parse_positive("128"), 128);

        expect_throws<std::invalid_argument>([] {
            (void)calc::parse_positive("-4");
        });
        expect_throws<std::domain_error>([] {
            (void)calc::safe_divide(10, 0);
        });
        expect_throws([] {
            (void)calc::parse_positive("abc");
        });

        expect_no_throw([] {
            expect_eq(calc::safe_divide(42, 6), 7);
        });
        require_no_throw([] {
            (void)calc::parse_positive("1");
        });
    });
});

} // namespace
