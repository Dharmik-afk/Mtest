// Deliberately omit `import std;` here and include `<mtest/macros.hpp>` and `<mtest/version.hpp>`
// BEFORE `import mtest;` to prove pure-macro headers + module hybrid compatibility without std visibility.
#include <mtest/version.hpp>
#include <mtest/macros.hpp>

import mtest;
import sample_math;

namespace {

struct CounterFixture {
    int base = 100;
    int bonus = 23;
    int compute() const noexcept { return base + bonus; }
};

struct GuardProbe {
    bool ok() const noexcept { return true; }
};

int g_macro_hook_counter = 0;

} // namespace

SUITE_BEGIN("macros_hybrid", "[hybrid]")

BEFORE_EACH() {
    ++g_macro_hook_counter;
}

AFTER_EACH() {
    --g_macro_hook_counter;
}

TEST("expression decomposition without import std", "[macros][expr]") {
    const int a = 7;
    const int b = 7;
    const bool flag = true;
    const bool off = false;
    const GuardProbe probe{};
    const GuardProbe* ptr = &probe;
    const GuardProbe* null_ptr = nullptr;
    const unsigned flags = 0x06u;
    const unsigned mask = 0x02u;

    EXPECT_EQ(g_macro_hook_counter, 1);
    EXPECT(a == b);
    EXPECT(a + 1 == 8);
    EXPECT(a < 10);
    EXPECT(flag);
    EXPECT_FALSE(off);
    EXPECT_FALSE(a == 99);
    EXPECT(ptr != nullptr && ptr->ok());
    EXPECT(null_ptr == nullptr || null_ptr->ok());
    EXPECT((flags & mask) != 0u);
    REQUIRE(a == 7);
}

SUITE_BEGIN("nested_macros_suite")

TEST("nested suite inherits parent hooks and composes name") {
    EXPECT_EQ(g_macro_hook_counter, 1);
    EXPECT_EQ(sample::add(3, 4), 7);
    REQUIRE_NE(sample::add(3, 4), 8);
    EXPECT_LT(1, 2);
    EXPECT_LE(2, 2);
    EXPECT_GT(5, 2);
    EXPECT_GE(5, 5);
    EXPECT_NEAR(1.0, 1.0005, 0.001);
}

SUITE_END()

FIXTURE(CounterFixture, "fixture inheritance works", "[fixture]") {
    INFO("checking CounterFixture state");
    EXPECT_EQ(compute(), 123);
    base = 200;
    REQUIRE_EQ(compute(), 223);
}

TEST("exception assertion macros") {
    EXPECT_THROWS(sample::safe_div(10, 0), sample::DivideByZeroError);
    REQUIRE_THROWS(sample::safe_div(10, 0), sample::DivideByZeroError);
    EXPECT_THROWS(sample::safe_div(1, 0));
    REQUIRE_THROWS(sample::safe_div(1, 0));
    EXPECT_NO_THROW(sample::safe_div(10, 2));
    REQUIRE_NO_THROW(sample::safe_div(10, 2));
}

SUITE_END()

// Outside any suite falls back to empty suite name.
TEST("outside any suite falls back to empty suite") {
    EXPECT_EQ(sample::safe_div(42, 6), 7);
    EXPECT_EQ(g_macro_hook_counter, 0);
    EXPECT_EQ(::mtest::version_major, MTEST_VERSION_MAJOR);
    EXPECT_EQ(::mtest::version_minor, MTEST_VERSION_MINOR);
    EXPECT_EQ(::mtest::version_patch, MTEST_VERSION_PATCH);
    EXPECT_EQ(::mtest::version_string, MTEST_VERSION_STRING);
}
