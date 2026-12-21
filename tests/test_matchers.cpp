import mtest;
import std;

#include <mtest/macros.hpp>

namespace {

struct EvenIntMatcher {
    bool match(int v) const noexcept { return (v % 2) == 0; }
    std::string describe() const { return "is an even integer"; }
    std::string describe_mismatch(int v) const {
        return std::to_string(v) + " is odd";
    }
};

struct CustomVec2 {
    int x{};
    int y{};
};

static_assert(mtest::Matcher<EvenIntMatcher, int>);

} // namespace

template <>
struct std::formatter<CustomVec2> : std::formatter<std::string> {
    auto format(const CustomVec2& v, auto& ctx) const {
        return std::formatter<std::string>::format(std::format("({}, {})", v.x, v.y), ctx);
    }
};

SUITE_BEGIN("matchers_and_formatting")

TEST("comparison and predicate matchers", "[matchers]") {
    EXPECT_THAT(42, mtest::eq(42));
    EXPECT_THAT(42, mtest::ne(99));
    EXPECT_THAT(5, mtest::lt(10));
    EXPECT_THAT(10, mtest::le(10));
    EXPECT_THAT(15, mtest::gt(10));
    EXPECT_THAT(10, mtest::ge(10));
    EXPECT_THAT(3.1415, mtest::near(3.14, 0.01));
    EXPECT_THAT(true, mtest::is_true());
    EXPECT_THAT(false, mtest::is_false());

    int x = 1;
    int* p = &x;
    int* np = nullptr;
    EXPECT_THAT(np, mtest::is_null());
    REQUIRE_THAT(p, mtest::not_null());
}

TEST("string and range matchers", "[matchers]") {
    const std::string greeting = "hello c++23 modules";
    EXPECT_THAT(greeting, mtest::contains("c++23"));
    EXPECT_THAT(greeting, mtest::starts_with("hello"));
    EXPECT_THAT(greeting, mtest::ends_with("modules"));

    const std::vector<int> evens{2, 4, 6, 8};
    EXPECT_THAT(evens, mtest::size_is(4uz));
    EXPECT_THAT(evens, mtest::contains(6));
    EXPECT_THAT(evens, mtest::each(EvenIntMatcher{}));
    EXPECT_THAT(std::vector<int>{}, mtest::is_empty());
}

TEST("optional and expected matchers", "[matchers]") {
    const std::optional<int> opt = 77;
    const std::optional<int> empty_opt = std::nullopt;
    EXPECT_THAT(opt, mtest::has_value());
    EXPECT_THAT(opt, mtest::has_value(mtest::gt(50)));
    EXPECT_THAT(empty_opt, mtest::not_(mtest::has_value()));

    const std::expected<int, std::string> ok = 12;
    const std::expected<int, std::string> err = std::unexpected(std::string{"bad input"});
    EXPECT_THAT(ok, mtest::has_value(mtest::eq(12)));
    EXPECT_THAT(err, mtest::has_error(mtest::contains("bad")));
    EXPECT_THAT(err, mtest::has_error());
}

TEST("combinators, custom formatter, and unified expect(val, matcher)", "[matchers]") {
    EXPECT_THAT(15, mtest::all_of(mtest::gt(10), mtest::lt(20), mtest::ne(16)));
    EXPECT_THAT(15, mtest::any_of(mtest::eq(1), mtest::eq(15)));
    EXPECT_THAT(15, mtest::not_(EvenIntMatcher{}));

    mtest::expect(22, EvenIntMatcher{});
    mtest::require(22, mtest::all_of(mtest::gt(10), mtest::lt(30)));

    const CustomVec2 v{3, 4};
    EXPECT_EQ(mtest::stringify(v), "(3, 4)");
}

SUITE_END()
