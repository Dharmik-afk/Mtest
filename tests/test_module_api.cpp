import mtest;
import sample_math;
import std;

namespace {

int g_suite_counter = 0;
int g_inner_hits = 0;
int g_standalone_setup = 0;

struct ModuleFixture {
    int base = 40;
    int delta = 2;
};

const mtest::Suite math_suite("math_module_api", [] {
    mtest::before_all([] {
        g_suite_counter = 10;
    });

    mtest::after_all([] {
        g_suite_counter = 0;
    });

    mtest::before_each([] {
        ++g_suite_counter;
    });

    mtest::test("addition works", "[smoke][math]", [] {
        mtest::expect_eq(sample::add(2, 3), 5);
        mtest::require_ne(sample::add(2, 3), 6);
        mtest::expect_ge(g_suite_counter, 11);
        mtest::info("counter={}", g_suite_counter);
    });

    mtest::test("factorial and exceptions", "[math]", [] {
        mtest::expect_eq(sample::factorial(5), 120);
        mtest::expect_throws<std::invalid_argument>([] {
            (void)sample::factorial(-1);
        });
        mtest::expect_no_throw([] {
            (void)sample::factorial(3);
        });
    });

    mtest::test("floating tolerance and ranges", [] {
        mtest::expect_near(3.14159, 3.1416, 0.001);
        const std::vector<int> a{1, 2, 3};
        const std::vector<int> b{1, 2, 3};
        mtest::expect_eq(a, b);
        mtest::expect(a, mtest::size_is(3uz));
    });

    mtest::test("deduced fixture parameter", [](ModuleFixture& f) {
        mtest::expect_eq(f.base + f.delta, 42);
        f.base += 8;
        mtest::expect_eq(f.base, 48);
    });

    mtest::test<ModuleFixture>("explicit fixture with generic lambda", "[fixture]", [](auto& f) {
        mtest::expect_eq(f.base, 40);
        mtest::expect_ge(g_suite_counter, 11);
    });

    mtest::Suite("nested", "[nested]", [] {
        mtest::before_all([] {
            g_inner_hits = 0;
        });

        mtest::before_each([] {
            ++g_inner_hits;
        });

        mtest::test("inherits parent hooks and tags", [] {
            mtest::expect_ge(g_suite_counter, 11);
            mtest::expect_ge(g_inner_hits, 1);
        });

        mtest::test("tracks inner hook", [] {
            mtest::expect_ge(g_inner_hits, 1);
        });
    });

    mtest::test("skipped via metadata", {.tags = {"skip_demo"}, .skip = true, .skip_reason = "demonstrating metadata skip"}, [] {
        mtest::fail("must not execute");
    });
});

const auto g_single_standalone = mtest::test("single namespace-scope standalone test", "[standalone]", [] {
    mtest::expect(true);
    mtest::expect_lt(1, 2);
    mtest::expect_le(2, 2);
    mtest::expect_gt(5, 3);
    mtest::expect_throws([] { throw 42; });
});

const mtest::Tests g_standalone_group = [] {
    mtest::before_each([] {
        g_standalone_setup = 7;
    });

    mtest::test("standalone group uses before_each", "[standalone]", [] {
        mtest::expect_eq(g_standalone_setup, 7);
    });

    mtest::test("runtime skip test", "[skip_demo]", [] {
        mtest::skip("skipped dynamically at runtime");
    });
};

} // namespace
