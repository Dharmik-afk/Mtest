import mtest;
import std;

#include <mtest/macros.hpp>

namespace {

struct even_int_matcher {
    bool match(int v) const noexcept { return (v % 2) == 0; }
    std::string describe() const { return "is an even integer"; }
    std::string describe_mismatch(int v) const {
        return std::to_string(v) + " is odd";
    }
};

struct custom_vec2 {
    int x{};
    int y{};
};

} // namespace

template <>
struct std::formatter<custom_vec2> : std::formatter<std::string> {
    auto format(const custom_vec2& v, auto& ctx) const {
        return std::formatter<std::string>::format(std::format("({}, {})", v.x, v.y), ctx);
    }
};

MTEST_SUITE_BEGIN("matchers_and_formatting")

MTEST_CASE("comparison and predicate matchers", "[matchers]") {
    MTEST_EXPECT_THAT(42, mtest::eq(42));
    MTEST_EXPECT_THAT(42, mtest::ne(99));
    MTEST_EXPECT_THAT(5, mtest::lt(10));
    MTEST_EXPECT_THAT(10, mtest::le(10));
    MTEST_EXPECT_THAT(15, mtest::gt(10));
    MTEST_EXPECT_THAT(10, mtest::ge(10));
    MTEST_EXPECT_THAT(3.1415, mtest::near(3.14, 0.01));
    MTEST_EXPECT_THAT(true, mtest::is_true());
    MTEST_EXPECT_THAT(false, mtest::is_false());

    int x = 1;
    int* p = &x;
    int* np = nullptr;
    MTEST_EXPECT_THAT(np, mtest::is_null());
    MTEST_REQUIRE_THAT(p, mtest::not_null());
}

MTEST_CASE("string and range matchers", "[matchers]") {
    const std::string greeting = "hello c++23 modules";
    MTEST_EXPECT_THAT(greeting, mtest::contains("c++23"));
    MTEST_EXPECT_THAT(greeting, mtest::starts_with("hello"));
    MTEST_EXPECT_THAT(greeting, mtest::ends_with("modules"));

    const std::vector<int> evens{2, 4, 6, 8};
    MTEST_EXPECT_THAT(evens, mtest::size_is(4uz));
    MTEST_EXPECT_THAT(evens, mtest::contains(6));
    MTEST_EXPECT_THAT(evens, mtest::each(even_int_matcher{}));
    MTEST_EXPECT_THAT(std::vector<int>{}, mtest::is_empty());
}

MTEST_CASE("optional and expected matchers", "[matchers]") {
    const std::optional<int> opt = 77;
    const std::optional<int> empty_opt = std::nullopt;
    MTEST_EXPECT_THAT(opt, mtest::has_value());
    MTEST_EXPECT_THAT(opt, mtest::has_value(mtest::gt(50)));
    MTEST_EXPECT_THAT(empty_opt, mtest::not_(mtest::has_value()));

    const std::expected<int, std::string> ok = 12;
    const std::expected<int, std::string> err = std::unexpected(std::string{"bad input"});
    MTEST_EXPECT_THAT(ok, mtest::has_value(mtest::eq(12)));
    MTEST_EXPECT_THAT(err, mtest::has_error(mtest::contains("bad")));
    MTEST_EXPECT_THAT(err, mtest::has_error());
}

MTEST_CASE("combinators and custom formatter", "[matchers]") {
    MTEST_EXPECT_THAT(15, mtest::all_of(mtest::gt(10), mtest::lt(20), mtest::ne(16)));
    MTEST_EXPECT_THAT(15, mtest::any_of(mtest::eq(1), mtest::eq(15)));
    MTEST_EXPECT_THAT(15, mtest::not_(even_int_matcher{}));

    const custom_vec2 v{3, 4};
    MTEST_EXPECT_EQ(mtest::stringify(v), "(3, 4)");
}

MTEST_SUITE_END()
