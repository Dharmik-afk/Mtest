export module mtest:assertions;

import std;
import :types;
import :format;
import :context;
import :expr;
import :matchers;

export namespace mtest::detail {

// Intentionally non-constexpr sentinel: failing constexpr assertions inside `if consteval`
// triggers a deterministic compile-time diagnostic mentioning `constexpr_assertion_failed`.
inline void constexpr_assertion_failed() noexcept {}

inline void record_pass() noexcept {
    if (g_active_context != nullptr) {
        g_active_context->record_pass();
    }
}

inline void record_failure(AssertionFailure failure) {
    if (g_active_context != nullptr) {
        g_active_context->record_failure(std::move(failure));
    }
}

template <typename MakeExpanded>
constexpr bool report_check(
    bool ok,
    FailureKind kind,
    std::string_view expr,
    std::string_view msg,
    SourceLocation loc,
    MakeExpanded&& make_expanded) {
    if consteval {
        if (!ok) {
            constexpr_assertion_failed();
        }
        return ok;
    } else {
        if (ok) {
            record_pass();
            return true;
        }
        record_failure(AssertionFailure{
            .message = std::string{msg},
            .expression = std::string{expr},
            .expanded = make_expanded(),
            .location = loc,
            .kind = kind,
        });
        if (kind == FailureKind::requirement) {
            throw AbortTestException{};
        }
        return false;
    }
}

constexpr bool record_assertion(
    bool passed,
    FailureKind kind,
    std::string_view expr,
    std::string_view msg = {},
    SourceLocation loc = SourceLocation::current()) {
    return report_check(passed, kind, expr, msg, loc, [] { return std::string{"false"}; });
}

constexpr bool record_assertion(
    const ExprResult& res,
    FailureKind kind,
    std::string_view expr,
    std::string_view msg = {},
    SourceLocation loc = SourceLocation::current()) {
    return report_check(res.passed, kind, expr, msg, loc, [&] { return res.expanded; });
}

template <typename T>
constexpr bool record_assertion(
    const ExprLhsRef<T>& lhs,
    FailureKind kind,
    std::string_view expr,
    std::string_view msg = {},
    SourceLocation loc = SourceLocation::current()) {
    const bool ok = static_cast<bool>(lhs);
    return report_check(ok, kind, expr, msg, loc, [&] { return stringify(lhs.value()); });
}

constexpr bool record_assertion_false(
    bool passed,
    FailureKind kind,
    std::string_view expr,
    std::string_view msg = {},
    SourceLocation loc = SourceLocation::current()) {
    if consteval {
        if (passed) {
            constexpr_assertion_failed();
        }
        return !passed;
    } else {
        return report_check(
            !passed,
            kind,
            "!(" + std::string{expr} + ")",
            msg,
            loc,
            [] { return std::string{"true"}; });
    }
}

constexpr bool record_assertion_false(
    const ExprResult& res,
    FailureKind kind,
    std::string_view expr,
    std::string_view msg = {},
    SourceLocation loc = SourceLocation::current()) {
    if consteval {
        if (res.passed) {
            constexpr_assertion_failed();
        }
        return !res.passed;
    } else {
        return report_check(
            !res.passed,
            kind,
            "!(" + std::string{expr} + ")",
            msg,
            loc,
            [] { return std::string{"evaluated to true"}; });
    }
}

template <typename T>
constexpr bool record_assertion_false(
    const ExprLhsRef<T>& lhs,
    FailureKind kind,
    std::string_view expr,
    std::string_view msg = {},
    SourceLocation loc = SourceLocation::current()) {
    const bool val = static_cast<bool>(lhs);
    if consteval {
        if (val) {
            constexpr_assertion_failed();
        }
        return !val;
    } else {
        return report_check(
            !val,
            kind,
            "!(" + std::string{expr} + ")",
            msg,
            loc,
            [&] { return stringify(lhs.value()); });
    }
}

template <typename L, typename R, typename Pred>
constexpr bool check_binary(
    const L& lhs,
    const R& rhs,
    Pred&& pred,
    std::string_view op,
    FailureKind kind,
    std::string_view msg,
    SourceLocation loc) {
    const bool ok = static_cast<bool>(pred(lhs, rhs));
    if consteval {
        if (!ok) {
            constexpr_assertion_failed();
        }
        return ok;
    } else {
        return report_check(
            ok,
            kind,
            "lhs " + std::string{op} + " rhs",
            msg,
            loc,
            [&] { return stringify(lhs) + " " + std::string{op} + " " + stringify(rhs); });
    }
}

template <typename L, typename R, typename Tol>
constexpr bool check_near(
    const L& lhs,
    const R& rhs,
    const Tol& tol,
    FailureKind kind,
    std::string_view msg,
    SourceLocation loc) {
    const auto diff = lhs >= rhs ? (lhs - rhs) : (rhs - lhs);
    const bool ok = static_cast<bool>(diff <= tol);
    return report_check(
        ok,
        kind,
        "|lhs - rhs| <= tolerance",
        msg,
        loc,
        [&] {
            return "|" + stringify(lhs) + " - " + stringify(rhs) + "| == " + stringify(diff) +
                   " (tolerance: " + stringify(tol) + ")";
        });
}

template <typename T, typename M>
constexpr bool check_matcher(
    const T& value,
    const M& m,
    FailureKind kind,
    std::string_view msg,
    SourceLocation loc) {
    const bool ok = static_cast<bool>(m.match(value));
    if consteval {
        if (!ok) {
            constexpr_assertion_failed();
        }
        return ok;
    } else {
        return report_check(
            ok,
            kind,
            "expected value " + m.describe(),
            msg,
            loc,
            [&] { return describe_mismatch_for(m, value); });
    }
}

template <typename Exc, typename Fn>
bool check_throws(Fn&& fn, FailureKind kind, std::string_view msg, SourceLocation loc) {
    try {
        std::invoke(std::forward<Fn>(fn));
    } catch (const AbortTestException&) {
        throw;
    } catch (const SkipTestException&) {
        throw;
    } catch (const Exc&) {
        record_pass();
        return true;
    } catch (const std::exception& ex) {
        record_failure(AssertionFailure{
            .message = msg.empty()
                ? "Expected exception of type '" + std::string{type_name<Exc>()} +
                  "', but caught std::exception: " + ex.what()
                : std::string{msg},
            .expression = "throws<" + std::string{type_name<Exc>()} + ">()",
            .expanded = std::string{"caught unexpected exception: "} + ex.what(),
            .location = loc,
            .kind = kind,
        });
        if (kind == FailureKind::requirement) {
            throw AbortTestException{};
        }
        return false;
    } catch (...) {
        record_failure(AssertionFailure{
            .message = msg.empty()
                ? "Expected exception of type '" + std::string{type_name<Exc>()} +
                  "', but caught unknown exception"
                : std::string{msg},
            .expression = "throws<" + std::string{type_name<Exc>()} + ">()",
            .expanded = "caught unknown exception type",
            .location = loc,
            .kind = kind,
        });
        if (kind == FailureKind::requirement) {
            throw AbortTestException{};
        }
        return false;
    }

    record_failure(AssertionFailure{
        .message = msg.empty()
            ? "Expected exception of type '" + std::string{type_name<Exc>()} + "', but none was thrown"
            : std::string{msg},
        .expression = "throws<" + std::string{type_name<Exc>()} + ">()",
        .expanded = "no exception thrown",
        .location = loc,
        .kind = FailureKind::missing_exception,
    });
    if (kind == FailureKind::requirement) {
        throw AbortTestException{};
    }
    return false;
}

template <typename Fn>
bool check_any_throw(Fn&& fn, FailureKind kind, std::string_view msg, SourceLocation loc) {
    try {
        std::invoke(std::forward<Fn>(fn));
    } catch (const AbortTestException&) {
        throw;
    } catch (const SkipTestException&) {
        throw;
    } catch (...) {
        record_pass();
        return true;
    }

    record_failure(AssertionFailure{
        .message = msg.empty() ? "Expected an exception to be thrown, but none was thrown" : std::string{msg},
        .expression = "any_throw()",
        .expanded = "no exception thrown",
        .location = loc,
        .kind = FailureKind::missing_exception,
    });
    if (kind == FailureKind::requirement) {
        throw AbortTestException{};
    }
    return false;
}

template <typename Fn>
bool check_no_throw(Fn&& fn, FailureKind kind, std::string_view msg, SourceLocation loc) {
    try {
        std::invoke(std::forward<Fn>(fn));
        record_pass();
        return true;
    } catch (const AbortTestException&) {
        throw;
    } catch (const SkipTestException&) {
        throw;
    } catch (const std::exception& ex) {
        record_failure(AssertionFailure{
            .message = msg.empty() ? std::string{"Unexpected exception thrown: "} + ex.what() : std::string{msg},
            .expression = "no_throw()",
            .expanded = std::string{"threw: "} + ex.what(),
            .location = loc,
            .kind = kind,
        });
    } catch (...) {
        record_failure(AssertionFailure{
            .message = msg.empty() ? "Unexpected unknown exception thrown" : std::string{msg},
            .expression = "no_throw()",
            .expanded = "threw unknown exception",
            .location = loc,
            .kind = kind,
        });
    }
    if (kind == FailureKind::requirement) {
        throw AbortTestException{};
    }
    return false;
}

} // namespace mtest::detail

export namespace mtest {

constexpr bool expect(bool condition, StringView message = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::record_assertion(condition, FailureKind::expectation, "condition", message, loc);
}

constexpr void require(bool condition, StringView message = {}, SourceLocation loc = SourceLocation::current()) {
    detail::record_assertion(condition, FailureKind::requirement, "condition", message, loc);
}

template <typename T, typename M>
    requires Matcher<M, T>
constexpr bool expect(const T& value, const M& m, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_matcher(value, m, FailureKind::expectation, msg, loc);
}

template <typename T, typename M>
    requires Matcher<M, T>
constexpr void require(const T& value, const M& m, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_matcher(value, m, FailureKind::requirement, msg, loc);
}

[[deprecated("use expect(...) instead (now constexpr)")]]
constexpr bool constexpr_expect(
    bool condition,
    StringView expression = {},
    SourceLocation loc = SourceLocation::current()) {
    if consteval {
        if (!condition) {
            detail::constexpr_assertion_failed();
        }
        return condition;
    } else {
        return detail::record_assertion(
            condition,
            FailureKind::expectation,
            expression.empty() ? "constexpr_expect" : expression,
            {},
            loc);
    }
}

template <typename L, typename R>
[[deprecated("use expect_eq(...) instead (now constexpr)")]]
constexpr bool constexpr_expect_eq(
    const L& lhs,
    const R& rhs,
    StringView expression = {},
    SourceLocation loc = SourceLocation::current()) {
    const bool ok = static_cast<bool>(lhs == rhs);
    if consteval {
        if (!ok) {
            detail::constexpr_assertion_failed();
        }
        return ok;
    } else {
        if (ok) {
            detail::record_pass();
            return true;
        }
        detail::record_failure(AssertionFailure{
            .message = {},
            .expression = expression.empty() ? "lhs == rhs" : std::string{expression},
            .expanded = stringify(lhs) + " == " + stringify(rhs),
            .location = loc,
            .kind = FailureKind::expectation,
        });
        return false;
    }
}

template <typename L, typename R>
constexpr bool expect_eq(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a == b; }, "==", FailureKind::expectation, msg, loc);
}

template <typename L, typename R>
constexpr void require_eq(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a == b; }, "==", FailureKind::requirement, msg, loc);
}

template <typename L, typename R>
constexpr bool expect_ne(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a != b; }, "!=", FailureKind::expectation, msg, loc);
}

template <typename L, typename R>
constexpr void require_ne(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a != b; }, "!=", FailureKind::requirement, msg, loc);
}

template <typename L, typename R>
constexpr bool expect_lt(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a < b; }, "<", FailureKind::expectation, msg, loc);
}

template <typename L, typename R>
constexpr void require_lt(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a < b; }, "<", FailureKind::requirement, msg, loc);
}

template <typename L, typename R>
constexpr bool expect_le(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a <= b; }, "<=", FailureKind::expectation, msg, loc);
}

template <typename L, typename R>
constexpr void require_le(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a <= b; }, "<=", FailureKind::requirement, msg, loc);
}

template <typename L, typename R>
constexpr bool expect_gt(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a > b; }, ">", FailureKind::expectation, msg, loc);
}

template <typename L, typename R>
constexpr void require_gt(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a > b; }, ">", FailureKind::requirement, msg, loc);
}

template <typename L, typename R>
constexpr bool expect_ge(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a >= b; }, ">=", FailureKind::expectation, msg, loc);
}

template <typename L, typename R>
constexpr void require_ge(const L& lhs, const R& rhs, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a >= b; }, ">=", FailureKind::requirement, msg, loc);
}

template <typename L, typename R, typename Tol>
constexpr bool expect_near(const L& lhs, const R& rhs, const Tol& tol, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_near(lhs, rhs, tol, FailureKind::expectation, msg, loc);
}

template <typename L, typename R, typename Tol>
constexpr void require_near(const L& lhs, const R& rhs, const Tol& tol, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_near(lhs, rhs, tol, FailureKind::requirement, msg, loc);
}

template <typename T, typename M>
    requires Matcher<M, T>
[[deprecated("use expect(value, matcher) instead")]]
constexpr bool expect_that(const T& value, const M& m, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return expect(value, m, msg, loc);
}

template <typename T, typename M>
    requires Matcher<M, T>
[[deprecated("use require(value, matcher) instead")]]
constexpr void require_that(const T& value, const M& m, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    require(value, m, msg, loc);
}

template <typename Exc = void, typename Fn>
bool expect_throws(Fn&& fn, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    if constexpr (std::is_void_v<Exc>) {
        return detail::check_any_throw(std::forward<Fn>(fn), FailureKind::expectation, msg, loc);
    } else {
        return detail::check_throws<Exc>(std::forward<Fn>(fn), FailureKind::expectation, msg, loc);
    }
}

template <typename Exc = void, typename Fn>
void require_throws(Fn&& fn, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    if constexpr (std::is_void_v<Exc>) {
        detail::check_any_throw(std::forward<Fn>(fn), FailureKind::requirement, msg, loc);
    } else {
        detail::check_throws<Exc>(std::forward<Fn>(fn), FailureKind::requirement, msg, loc);
    }
}

template <typename Fn>
[[deprecated("use expect_throws(fn) instead")]]
bool expect_any_throw(Fn&& fn, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_any_throw(std::forward<Fn>(fn), FailureKind::expectation, msg, loc);
}

template <typename Fn>
[[deprecated("use require_throws(fn) instead")]]
void require_any_throw(Fn&& fn, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_any_throw(std::forward<Fn>(fn), FailureKind::requirement, msg, loc);
}

template <typename Fn>
bool expect_no_throw(Fn&& fn, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    return detail::check_no_throw(std::forward<Fn>(fn), FailureKind::expectation, msg, loc);
}

template <typename Fn>
void require_no_throw(Fn&& fn, StringView msg = {}, SourceLocation loc = SourceLocation::current()) {
    detail::check_no_throw(std::forward<Fn>(fn), FailureKind::requirement, msg, loc);
}

inline void fail(StringView message = "explicit failure", SourceLocation loc = SourceLocation::current()) {
    detail::record_failure(AssertionFailure{
        .message = std::string{message},
        .expression = "fail()",
        .expanded = std::string{message},
        .location = loc,
        .kind = FailureKind::custom,
    });
}

[[noreturn]] inline void fatal_fail(StringView message = "explicit fatal failure", SourceLocation loc = SourceLocation::current()) {
    detail::record_failure(AssertionFailure{
        .message = std::string{message},
        .expression = "fatal_fail()",
        .expanded = std::string{message},
        .location = loc,
        .kind = FailureKind::requirement,
    });
    throw AbortTestException{};
}

[[noreturn]] inline void skip(StringView reason = {}, SourceLocation = SourceLocation::current()) {
    throw SkipTestException{std::string{reason}};
}

} // namespace mtest
