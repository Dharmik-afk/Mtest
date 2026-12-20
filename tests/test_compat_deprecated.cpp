import mtest;
import std;

#define MTEST_SHORT_MACROS
#include <mtest/macros.hpp>

#if defined(__clang__)
    #pragma clang diagnostic push
    #pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

namespace {

struct CompatFixture {
    int value = 9;
};

using CompatTypes = mtest::type_list<int, long>;

} // namespace

MTEST_SUITE_BEGIN("compat_deprecated_macros")

MTEST_CASE("legacy MTEST_CASE and assertions", "[compat]") {
    MTEST_EXPECT_THAT(5, mtest::eq(5));
    MTEST_REQUIRE_THAT(5, mtest::gt(0));
    MTEST_EXPECT_ANY_THROW(throw 1);
    MTEST_REQUIRE_ANY_THROW(throw 2);
    MTEST_CONSTEXPR_EXPECT(2 + 2 == 4);
    MTEST_CONSTEXPR_EXPECT_EQ(3 * 3, 9);
}

TEST_CASE("legacy short TEST_CASE alias") {
    EXPECT_THAT(10, mtest::ge(10));
    EXPECT_ANY_THROW(throw 42);
    CONSTEXPR_EXPECT(true);
    CONSTEXPR_EXPECT_EQ(1 + 2, 3);
}

MTEST_FIXTURE(CompatFixture, "legacy MTEST_FIXTURE") {
    MTEST_EXPECT_EQ(value, 9);
}

TEST_FIXTURE(CompatFixture, "legacy TEST_FIXTURE") {
    EXPECT_EQ(value, 9);
}

MTEST_TYPED_LIST("legacy MTEST_TYPED_LIST", T, CompatTypes) {
    MTEST_EXPECT(std::is_integral_v<T>);
}

TYPED_TEST_LIST("legacy TYPED_TEST_LIST", T, CompatTypes) {
    EXPECT(std::is_integral_v<T>);
}

MTEST_SUITE_END()

namespace {

const mtest::suite legacy_builder_suite(
    "compat_deprecated_builder",
    [](mtest::suite_builder& s) {
        s.test("suite_builder test and deprecated assertions", [] {
            mtest::expect_that(7, mtest::eq(7));
            mtest::require_that(7, mtest::lt(10));
            mtest::expect_any_throw([] { throw 1; });
            mtest::require_any_throw([] { throw 2; });
            mtest::constexpr_expect(1 == 1);
            mtest::constexpr_expect_eq(2 + 2, 4);
        }, {.tags = {"compat"}});

        s.constexpr_test<[]() constexpr {
            mtest::constexpr_expect_eq(6 * 7, 42);
        }>("suite_builder nttp constexpr");
    },
    {.tags = {"compat"}});

const mtest::tests legacy_trailing_opts = [] {
    mtest::test("trailing test_options", [] {
        mtest::expect(true);
    }, {.tags = {"compat"}});

    mtest::constexpr_test("trailing constexpr opts", []() constexpr {
        mtest::constexpr_expect(true);
    }, {.tags = {"compat"}});

    mtest::constexpr_test<[]() constexpr {
        mtest::constexpr_expect_eq(1 + 1, 2);
    }>("free nttp constexpr", {.tags = {"compat"}});

    mtest::parameterized("trailing param opts", std::array{1, 2}, [](int n) {
        mtest::expect_gt(n, 0);
    }, {.tags = {"compat"}});

    mtest::typed<int, long>("trailing typed opts", []<typename T>() {
        mtest::expect(std::is_integral_v<T>);
    }, {.tags = {"compat"}});

    mtest::typed("trailing type_list opts", CompatTypes{}, []<typename T>() {
        mtest::expect(std::is_integral_v<T>);
    }, {.tags = {"compat"}});
};

} // namespace

#if defined(__clang__)
    #pragma clang diagnostic pop
#elif defined(__GNUC__)
    #pragma GCC diagnostic pop
#endif
