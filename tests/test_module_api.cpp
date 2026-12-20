import mtest;
import sample_math;
import std;

namespace {

int g_suite_counter = 0;

const mtest::suite math_suite("math_module_api", [](mtest::suite_builder& s) {
    s.before_all([] {
        g_suite_counter = 10;
    });

    s.after_all([] {
        g_suite_counter = 0;
    });

    s.before_each([] {
        ++g_suite_counter;
    });

    s.test("addition works", [] {
        mtest::expect_eq(sample::add(2, 3), 5);
        mtest::require_ne(sample::add(2, 3), 6);
        mtest::expect_ge(g_suite_counter, 11);
    }, {.tags = {"smoke", "math"}});

    s.test("factorial and exceptions", [] {
        mtest::expect_eq(sample::factorial(5), 120);
        mtest::expect_throws<std::invalid_argument>([] {
            (void)sample::factorial(-1);
        });
        mtest::expect_no_throw([] {
            (void)sample::factorial(3);
        });
    }, {.tags = {"math"}});

    s.test("floating tolerance and ranges", [] {
        mtest::expect_near(3.14159, 3.1416, 0.001);
        const std::vector<int> a{1, 2, 3};
        const std::vector<int> b{1, 2, 3};
        mtest::expect_eq(a, b);
    });

    s.test("skipped via metadata", [] {
        mtest::fail("must not execute");
    }, {.tags = {"skip_demo"}, .skip = true, .skip_reason = "demonstrating metadata skip"});
});

struct registrar_init {
    registrar_init() {
        mtest::test("standalone pure module test", [] {
            mtest::expect(true);
            mtest::expect_lt(1, 2);
            mtest::expect_le(2, 2);
            mtest::expect_gt(5, 3);
            mtest::expect_any_throw([] { throw 42; });
        }, {.tags = {"standalone"}});

        mtest::test("runtime skip test", [] {
            mtest::skip("skipped dynamically at runtime");
        }, {.tags = {"skip_demo"}});
    }
};

const registrar_init g_standalone_reg{};

} // namespace
