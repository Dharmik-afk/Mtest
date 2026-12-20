export module mtest:matchers;

import std;
import :types;
import :format;

export namespace mtest {

template <typename M, typename T>
concept Matcher = requires(const M& m, const T& value) {
    { m.match(value) } -> std::convertible_to<bool>;
    { m.describe() } -> std::convertible_to<std::string>;
};

template <typename M, typename T>
concept matcher = Matcher<M, T>;

} // namespace mtest

export namespace mtest::detail {

template <typename M, typename T>
std::string describe_mismatch_for(const M& m, const T& value) {
    if constexpr (requires(const M& matcher_ref, const T& val) {
        { matcher_ref.describe_mismatch(val) } -> std::convertible_to<std::string>;
    }) {
        return m.describe_mismatch(value);
    } else {
        return "actual value was " + stringify(value);
    }
}

} // namespace mtest::detail

export namespace mtest::matchers {

template <typename Expected>
struct EqMatcher {
    Expected expected;

    template <typename T>
    constexpr bool match(const T& value) const {
        return static_cast<bool>(value == expected);
    }

    std::string describe() const {
        return "is equal to " + stringify(expected);
    }
};

template <typename Expected>
struct NeMatcher {
    Expected expected;

    template <typename T>
    constexpr bool match(const T& value) const {
        return static_cast<bool>(value != expected);
    }

    std::string describe() const {
        return "is not equal to " + stringify(expected);
    }
};

template <typename Bound>
struct LtMatcher {
    Bound bound;
    template <typename T>
    constexpr bool match(const T& value) const { return static_cast<bool>(value < bound); }
    std::string describe() const { return "is < " + stringify(bound); }
};

template <typename Bound>
struct LeMatcher {
    Bound bound;
    template <typename T>
    constexpr bool match(const T& value) const { return static_cast<bool>(value <= bound); }
    std::string describe() const { return "is <= " + stringify(bound); }
};

template <typename Bound>
struct GtMatcher {
    Bound bound;
    template <typename T>
    constexpr bool match(const T& value) const { return static_cast<bool>(value > bound); }
    std::string describe() const { return "is > " + stringify(bound); }
};

template <typename Bound>
struct GeMatcher {
    Bound bound;
    template <typename T>
    constexpr bool match(const T& value) const { return static_cast<bool>(value >= bound); }
    std::string describe() const { return "is >= " + stringify(bound); }
};

template <typename Target, typename Tol>
struct NearMatcher {
    Target target;
    Tol tolerance;

    template <typename T>
    constexpr bool match(const T& value) const {
        const auto diff = value >= target ? (value - target) : (target - value);
        return static_cast<bool>(diff <= tolerance);
    }

    std::string describe() const {
        return "is within " + stringify(tolerance) + " of " + stringify(target);
    }
};

struct BoolMatcher {
    bool expected;
    template <typename T>
    constexpr bool match(const T& value) const { return static_cast<bool>(value) == expected; }
    std::string describe() const { return expected ? "is true" : "is false"; }
};

struct NullMatcher {
    bool expect_null;
    template <typename T>
    constexpr bool match(const T& value) const {
        return expect_null ? (value == nullptr) : (value != nullptr);
    }
    std::string describe() const { return expect_null ? "is null" : "is not null"; }
};

template <typename Elem>
struct ContainsMatcher {
    Elem needle;

    template <typename T>
    constexpr bool match(const T& container) const {
        using U = std::remove_cvref_t<T>;
        if constexpr (std::is_same_v<U, std::string> || std::is_same_v<U, std::string_view> ||
                      std::is_same_v<U, const char*>) {
            return std::string_view(container).find(needle) != std::string_view::npos;
        } else {
            return std::ranges::find(container, needle) != std::ranges::end(container);
        }
    }

    std::string describe() const {
        return "contains " + stringify(needle);
    }
};

struct PrefixMatcher {
    std::string prefix;
    template <typename T>
    constexpr bool match(const T& value) const { return std::string_view(value).starts_with(prefix); }
    std::string describe() const { return "starts with " + stringify(prefix); }
};

struct SuffixMatcher {
    std::string suffix;
    template <typename T>
    constexpr bool match(const T& value) const { return std::string_view(value).ends_with(suffix); }
    std::string describe() const { return "ends with " + stringify(suffix); }
};

struct SizeMatcher {
    std::size_t expected_size;
    template <typename T>
    constexpr bool match(const T& container) const { return std::ranges::size(container) == expected_size; }
    std::string describe() const { return "has size " + std::to_string(expected_size); }
};

struct EmptyMatcher {
    template <typename T>
    constexpr bool match(const T& container) const { return std::ranges::empty(container); }
    std::string describe() const { return "is empty"; }
};

template <typename Inner>
struct EachMatcher {
    Inner inner;

    template <typename Container>
    constexpr bool match(const Container& c) const {
        for (const auto& elem : c) {
            if (!inner.match(elem)) {
                return false;
            }
        }
        return true;
    }

    std::string describe() const {
        return "every element " + inner.describe();
    }
};

struct HasValueAnyMatcher {
    template <typename T>
    constexpr bool match(const T& opt_or_exp) const { return static_cast<bool>(opt_or_exp.has_value()); }
    std::string describe() const { return "has a value"; }
};

template <typename Inner>
struct HasValueMatcher {
    Inner inner;
    template <typename T>
    constexpr bool match(const T& opt_or_exp) const {
        return opt_or_exp.has_value() && static_cast<bool>(inner.match(*opt_or_exp));
    }
    std::string describe() const { return "has a value that " + inner.describe(); }
};

struct HasErrorAnyMatcher {
    template <typename T>
    constexpr bool match(const T& exp) const { return !exp.has_value(); }
    std::string describe() const { return "has an error"; }
};

template <typename Inner>
struct HasErrorMatcher {
    Inner inner;
    template <typename T>
    constexpr bool match(const T& exp) const {
        return !exp.has_value() && static_cast<bool>(inner.match(exp.error()));
    }
    std::string describe() const { return "has an error that " + inner.describe(); }
};

template <typename... Ms>
struct AllOfMatcher {
    std::tuple<Ms...> parts;

    template <typename T>
    constexpr bool match(const T& value) const {
        return std::apply([&](const auto&... ms) { return (static_cast<bool>(ms.match(value)) && ...); }, parts);
    }

    std::string describe() const {
        std::string out = "(";
        std::apply(
            [&](const auto&... ms) {
                std::size_t idx = 0;
                ((out += (idx++ > 0 ? " and " : "") + ms.describe()), ...);
            },
            parts);
        out += ")";
        return out;
    }
};

template <typename... Ms>
struct AnyOfMatcher {
    std::tuple<Ms...> parts;

    template <typename T>
    constexpr bool match(const T& value) const {
        return std::apply([&](const auto&... ms) { return (static_cast<bool>(ms.match(value)) || ...); }, parts);
    }

    std::string describe() const {
        std::string out = "(";
        std::apply(
            [&](const auto&... ms) {
                std::size_t idx = 0;
                ((out += (idx++ > 0 ? " or " : "") + ms.describe()), ...);
            },
            parts);
        out += ")";
        return out;
    }
};

template <typename M>
struct NotMatcher {
    M inner;

    template <typename T>
    constexpr bool match(const T& value) const { return !static_cast<bool>(inner.match(value)); }

    std::string describe() const { return "not (" + inner.describe() + ")"; }
};

template <typename T>
constexpr auto eq(T&& val) { return EqMatcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
constexpr auto ne(T&& val) { return NeMatcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
constexpr auto lt(T&& val) { return LtMatcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
constexpr auto le(T&& val) { return LeMatcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
constexpr auto gt(T&& val) { return GtMatcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
constexpr auto ge(T&& val) { return GeMatcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T, typename Tol>
constexpr auto near(T&& target, Tol&& tol) {
    return NearMatcher<std::decay_t<T>, std::decay_t<Tol>>{std::forward<T>(target), std::forward<Tol>(tol)};
}

constexpr auto is_true() { return BoolMatcher{true}; }
constexpr auto is_false() { return BoolMatcher{false}; }
constexpr auto is_null() { return NullMatcher{true}; }
constexpr auto not_null() { return NullMatcher{false}; }

template <typename T>
constexpr auto contains(T&& val) { return ContainsMatcher<std::decay_t<T>>{std::forward<T>(val)}; }

constexpr auto starts_with(std::string_view prefix) { return PrefixMatcher{std::string{prefix}}; }
constexpr auto ends_with(std::string_view suffix) { return SuffixMatcher{std::string{suffix}}; }
constexpr auto size_is(std::size_t n) { return SizeMatcher{n}; }
constexpr auto is_empty() { return EmptyMatcher{}; }

template <typename M>
constexpr auto each(M&& m) { return EachMatcher<std::decay_t<M>>{std::forward<M>(m)}; }

constexpr auto has_value() { return HasValueAnyMatcher{}; }

template <typename M>
constexpr auto has_value(M&& m) { return HasValueMatcher<std::decay_t<M>>{std::forward<M>(m)}; }

constexpr auto has_error() { return HasErrorAnyMatcher{}; }

template <typename M>
constexpr auto has_error(M&& m) { return HasErrorMatcher<std::decay_t<M>>{std::forward<M>(m)}; }

template <typename... Ms>
constexpr auto all_of(Ms&&... ms) {
    return AllOfMatcher<std::decay_t<Ms>...>{std::tuple<std::decay_t<Ms>...>{std::forward<Ms>(ms)...}};
}

template <typename... Ms>
constexpr auto any_of(Ms&&... ms) {
    return AnyOfMatcher<std::decay_t<Ms>...>{std::tuple<std::decay_t<Ms>...>{std::forward<Ms>(ms)...}};
}

template <typename M>
constexpr auto not_(M&& m) {
    return NotMatcher<std::decay_t<M>>{std::forward<M>(m)};
}

} // namespace mtest::matchers

export namespace mtest {

using matchers::all_of;
using matchers::any_of;
using matchers::contains;
using matchers::each;
using matchers::ends_with;
using matchers::eq;
using matchers::ge;
using matchers::gt;
using matchers::has_error;
using matchers::has_value;
using matchers::is_empty;
using matchers::is_false;
using matchers::is_null;
using matchers::is_true;
using matchers::le;
using matchers::lt;
using matchers::ne;
using matchers::near;
using matchers::not_;
using matchers::not_null;
using matchers::size_is;
using matchers::starts_with;

} // namespace mtest
