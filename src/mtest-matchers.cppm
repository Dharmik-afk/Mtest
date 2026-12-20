export module mtest:matchers;

import std;
import :types;
import :format;

export namespace mtest {

template <typename M, typename T>
concept matcher = requires(const M& m, const T& value) {
    { m.match(value) } -> std::convertible_to<bool>;
    { m.describe() } -> std::convertible_to<std::string>;
};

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
struct eq_matcher {
    Expected expected;

    template <typename T>
    bool match(const T& value) const {
        return static_cast<bool>(value == expected);
    }

    std::string describe() const {
        return "is equal to " + stringify(expected);
    }
};

template <typename Expected>
struct ne_matcher {
    Expected expected;

    template <typename T>
    bool match(const T& value) const {
        return static_cast<bool>(value != expected);
    }

    std::string describe() const {
        return "is not equal to " + stringify(expected);
    }
};

template <typename Bound>
struct lt_matcher {
    Bound bound;
    template <typename T>
    bool match(const T& value) const { return static_cast<bool>(value < bound); }
    std::string describe() const { return "is < " + stringify(bound); }
};

template <typename Bound>
struct le_matcher {
    Bound bound;
    template <typename T>
    bool match(const T& value) const { return static_cast<bool>(value <= bound); }
    std::string describe() const { return "is <= " + stringify(bound); }
};

template <typename Bound>
struct gt_matcher {
    Bound bound;
    template <typename T>
    bool match(const T& value) const { return static_cast<bool>(value > bound); }
    std::string describe() const { return "is > " + stringify(bound); }
};

template <typename Bound>
struct ge_matcher {
    Bound bound;
    template <typename T>
    bool match(const T& value) const { return static_cast<bool>(value >= bound); }
    std::string describe() const { return "is >= " + stringify(bound); }
};

template <typename Target, typename Tol>
struct near_matcher {
    Target target;
    Tol tolerance;

    template <typename T>
    bool match(const T& value) const {
        const auto diff = value >= target ? (value - target) : (target - value);
        return static_cast<bool>(diff <= tolerance);
    }

    std::string describe() const {
        return "is within " + stringify(tolerance) + " of " + stringify(target);
    }
};

struct bool_matcher {
    bool expected;
    template <typename T>
    bool match(const T& value) const { return static_cast<bool>(value) == expected; }
    std::string describe() const { return expected ? "is true" : "is false"; }
};

struct null_matcher {
    bool expect_null;
    template <typename T>
    bool match(const T& value) const {
        return expect_null ? (value == nullptr) : (value != nullptr);
    }
    std::string describe() const { return expect_null ? "is null" : "is not null"; }
};

template <typename Elem>
struct contains_matcher {
    Elem needle;

    template <typename T>
    bool match(const T& container) const {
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

struct prefix_matcher {
    std::string prefix;
    template <typename T>
    bool match(const T& value) const { return std::string_view(value).starts_with(prefix); }
    std::string describe() const { return "starts with " + stringify(prefix); }
};

struct suffix_matcher {
    std::string suffix;
    template <typename T>
    bool match(const T& value) const { return std::string_view(value).ends_with(suffix); }
    std::string describe() const { return "ends with " + stringify(suffix); }
};

struct size_matcher {
    std::size_t expected_size;
    template <typename T>
    bool match(const T& container) const { return std::ranges::size(container) == expected_size; }
    std::string describe() const { return "has size " + std::to_string(expected_size); }
};

struct empty_matcher {
    template <typename T>
    bool match(const T& container) const { return std::ranges::empty(container); }
    std::string describe() const { return "is empty"; }
};

template <typename Inner>
struct each_matcher {
    Inner inner;

    template <typename Container>
    bool match(const Container& c) const {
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

struct has_value_any_matcher {
    template <typename T>
    bool match(const T& opt_or_exp) const { return static_cast<bool>(opt_or_exp.has_value()); }
    std::string describe() const { return "has a value"; }
};

template <typename Inner>
struct has_value_matcher {
    Inner inner;
    template <typename T>
    bool match(const T& opt_or_exp) const {
        return opt_or_exp.has_value() && static_cast<bool>(inner.match(*opt_or_exp));
    }
    std::string describe() const { return "has a value that " + inner.describe(); }
};

struct has_error_any_matcher {
    template <typename T>
    bool match(const T& exp) const { return !exp.has_value(); }
    std::string describe() const { return "has an error"; }
};

template <typename Inner>
struct has_error_matcher {
    Inner inner;
    template <typename T>
    bool match(const T& exp) const {
        return !exp.has_value() && static_cast<bool>(inner.match(exp.error()));
    }
    std::string describe() const { return "has an error that " + inner.describe(); }
};

template <typename... Ms>
struct all_of_matcher {
    std::tuple<Ms...> parts;

    template <typename T>
    bool match(const T& value) const {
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
struct any_of_matcher {
    std::tuple<Ms...> parts;

    template <typename T>
    bool match(const T& value) const {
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
struct not_matcher {
    M inner;

    template <typename T>
    bool match(const T& value) const { return !static_cast<bool>(inner.match(value)); }

    std::string describe() const { return "not (" + inner.describe() + ")"; }
};

template <typename T>
auto eq(T&& val) { return eq_matcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
auto ne(T&& val) { return ne_matcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
auto lt(T&& val) { return lt_matcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
auto le(T&& val) { return le_matcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
auto gt(T&& val) { return gt_matcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T>
auto ge(T&& val) { return ge_matcher<std::decay_t<T>>{std::forward<T>(val)}; }

template <typename T, typename Tol>
auto near(T&& target, Tol&& tol) {
    return near_matcher<std::decay_t<T>, std::decay_t<Tol>>{std::forward<T>(target), std::forward<Tol>(tol)};
}

inline auto is_true() { return bool_matcher{true}; }
inline auto is_false() { return bool_matcher{false}; }
inline auto is_null() { return null_matcher{true}; }
inline auto not_null() { return null_matcher{false}; }

template <typename T>
auto contains(T&& val) { return contains_matcher<std::decay_t<T>>{std::forward<T>(val)}; }

inline auto starts_with(std::string_view prefix) { return prefix_matcher{std::string{prefix}}; }
inline auto ends_with(std::string_view suffix) { return suffix_matcher{std::string{suffix}}; }
inline auto size_is(std::size_t n) { return size_matcher{n}; }
inline auto is_empty() { return empty_matcher{}; }

template <typename M>
auto each(M&& m) { return each_matcher<std::decay_t<M>>{std::forward<M>(m)}; }

inline auto has_value() { return has_value_any_matcher{}; }

template <typename M>
auto has_value(M&& m) { return has_value_matcher<std::decay_t<M>>{std::forward<M>(m)}; }

inline auto has_error() { return has_error_any_matcher{}; }

template <typename M>
auto has_error(M&& m) { return has_error_matcher<std::decay_t<M>>{std::forward<M>(m)}; }

template <typename... Ms>
auto all_of(Ms&&... ms) {
    return all_of_matcher<std::decay_t<Ms>...>{std::tuple<std::decay_t<Ms>...>{std::forward<Ms>(ms)...}};
}

template <typename... Ms>
auto any_of(Ms&&... ms) {
    return any_of_matcher<std::decay_t<Ms>...>{std::tuple<std::decay_t<Ms>...>{std::forward<Ms>(ms)...}};
}

template <typename M>
auto not_(M&& m) {
    return not_matcher<std::decay_t<M>>{std::forward<M>(m)};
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
