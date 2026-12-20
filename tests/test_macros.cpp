// Deliberately omit `import std;` here and include `<mtest/macros.hpp>` BEFORE `import mtest;`
// to prove pure-macro header + module hybrid compatibility without std visibility.
#include <mtest/macros.hpp>

import mtest;
import sample_math;

namespace {

struct counter_fixture {
    int base = 100;
    int bonus = 23;
    int compute() const noexcept { return base + bonus; }
};

struct guard_probe {
    bool ok() const noexcept { return true; }
};

} // namespace

MTEST_SUITE_BEGIN("macros_hybrid")

MTEST_CASE("expression decomposition without import std", "[macros][expr]") {
    const int a = 7;
    const int b = 7;
    const bool flag = true;
    const bool off = false;
    const guard_probe probe{};
    const guard_probe* ptr = &probe;
    const guard_probe* null_ptr = nullptr;
    const unsigned flags = 0x06u;
    const unsigned mask = 0x02u;

    MTEST_EXPECT(a == b);
    MTEST_EXPECT(a + 1 == 8);
    MTEST_EXPECT(a < 10);
    MTEST_EXPECT(flag);
    MTEST_EXPECT_FALSE(off);
    MTEST_EXPECT_FALSE(a == 99);
    MTEST_EXPECT(ptr != nullptr && ptr->ok());
    MTEST_EXPECT(null_ptr == nullptr || null_ptr->ok());
    MTEST_EXPECT((flags & mask) != 0u);
    MTEST_REQUIRE(a == 7);
}

MTEST_SUITE_BEGIN("nested_macros_suite")

MTEST_CASE("nested suite name lookup") {
    MTEST_EXPECT_EQ(sample::add(3, 4), 7);
    MTEST_REQUIRE_NE(sample::add(3, 4), 8);
    MTEST_EXPECT_LT(1, 2);
    MTEST_EXPECT_LE(2, 2);
    MTEST_EXPECT_GT(5, 2);
    MTEST_EXPECT_GE(5, 5);
    MTEST_EXPECT_NEAR(1.0, 1.0005, 0.001);
}

MTEST_SUITE_END()

MTEST_FIXTURE(counter_fixture, "fixture inheritance works", "[fixture]") {
    MTEST_INFO("checking counter_fixture state");
    MTEST_EXPECT_EQ(compute(), 123);
    base = 200;
    MTEST_REQUIRE_EQ(compute(), 223);
}

MTEST_CASE("exception assertion macros") {
    MTEST_EXPECT_THROWS(sample::safe_div(10, 0), sample::divide_by_zero_error);
    MTEST_REQUIRE_THROWS(sample::safe_div(10, 0), sample::divide_by_zero_error);
    MTEST_EXPECT_ANY_THROW(sample::safe_div(1, 0));
    MTEST_EXPECT_NO_THROW(sample::safe_div(10, 2));
    MTEST_REQUIRE_NO_THROW(sample::safe_div(10, 2));
}

MTEST_SUITE_END()

// Outside any suite falls back to empty suite name.
MTEST_CASE("outside any suite falls back to empty suite") {
    MTEST_EXPECT_EQ(sample::safe_div(42, 6), 7);
}
