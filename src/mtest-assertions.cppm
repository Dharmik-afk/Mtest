export module mtest:assertions;

import std;
import :types;
import :format;
import :context;
import :expr;
import :matchers;

export namespace mtest::detail {

// Intentionally non-constexpr sentinel: failing constexpr_expect inside `if consteval`
// triggers a deterministic compile-time diagnostic mentioning `constexpr_assertion_failed`.
inline void constexpr_assertion_failed() noexcept {}

inline void record_pass() noexcept {
    if (g_active_context != nullptr) {
        g_active_context->record_pass();
    }
}

inline void record_failure(assertion_failure failure) {
    if (g_active_context != nullptr) {
        g_active_context->record_failure(std::move(failure));
    }
}

inline bool record_assertion(
    bool passed,
    failure_kind kind,
    std::string_view expr,
    std::string_view msg = {},
    source_location loc = source_location::current()) {
    if (passed) {
        record_pass();
        return true;
    }
    record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = std::string{expr},
        .expanded = "false",
        .location = loc,
        .kind = kind,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

inline bool record_assertion(
    const expr_result& res,
    failure_kind kind,
    std::string_view expr,
    std::string_view msg = {},
    source_location loc = source_location::current()) {
    if (res.passed) {
        record_pass();
        return true;
    }
    record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = std::string{expr},
        .expanded = res.expanded,
        .location = loc,
        .kind = kind,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

template <typename T>
bool record_assertion(
    const expr_lhs_ref<T>& lhs,
    failure_kind kind,
    std::string_view expr,
    std::string_view msg = {},
    source_location loc = source_location::current()) {
    const bool ok = static_cast<bool>(lhs);
    if (ok) {
        record_pass();
        return true;
    }
    record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = std::string{expr},
        .expanded = stringify(lhs.value()),
        .location = loc,
        .kind = kind,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

inline bool record_assertion_false(
    bool passed,
    failure_kind kind,
    std::string_view expr,
    std::string_view msg = {},
    source_location loc = source_location::current()) {
    if (!passed) {
        record_pass();
        return true;
    }
    record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = "!(" + std::string{expr} + ")",
        .expanded = "true",
        .location = loc,
        .kind = kind,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

inline bool record_assertion_false(
    const expr_result& res,
    failure_kind kind,
    std::string_view expr,
    std::string_view msg = {},
    source_location loc = source_location::current()) {
    if (!res.passed) {
        record_pass();
        return true;
    }
    record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = "!(" + std::string{expr} + ")",
        .expanded = "evaluated to true",
        .location = loc,
        .kind = kind,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

template <typename T>
bool record_assertion_false(
    const expr_lhs_ref<T>& lhs,
    failure_kind kind,
    std::string_view expr,
    std::string_view msg = {},
    source_location loc = source_location::current()) {
    const bool val = static_cast<bool>(lhs);
    if (!val) {
        record_pass();
        return true;
    }
    record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = "!(" + std::string{expr} + ")",
        .expanded = stringify(lhs.value()),
        .location = loc,
        .kind = kind,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

template <typename L, typename R, typename Pred>
bool check_binary(
    const L& lhs,
    const R& rhs,
    Pred&& pred,
    std::string_view op,
    failure_kind kind,
    std::string_view msg,
    source_location loc) {
    if (pred(lhs, rhs)) {
        record_pass();
        return true;
    }
    record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = "lhs " + std::string{op} + " rhs",
        .expanded = stringify(lhs) + " " + std::string{op} + " " + stringify(rhs),
        .location = loc,
        .kind = kind,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

template <typename Exc, typename Fn>
bool check_throws(Fn&& fn, failure_kind kind, std::string_view msg, source_location loc) {
    try {
        std::invoke(std::forward<Fn>(fn));
    } catch (const abort_test_exception&) {
        throw;
    } catch (const skip_test_exception&) {
        throw;
    } catch (const Exc&) {
        record_pass();
        return true;
    } catch (const std::exception& ex) {
        record_failure(assertion_failure{
            .message = msg.empty()
                ? "Expected exception of type '" + std::string{type_name<Exc>()} +
                  "', but caught std::exception: " + ex.what()
                : std::string{msg},
            .expression = "throws<" + std::string{type_name<Exc>()} + ">()",
            .expanded = std::string{"caught unexpected exception: "} + ex.what(),
            .location = loc,
            .kind = kind,
        });
        if (kind == failure_kind::requirement) {
            throw abort_test_exception{};
        }
        return false;
    } catch (...) {
        record_failure(assertion_failure{
            .message = msg.empty()
                ? "Expected exception of type '" + std::string{type_name<Exc>()} +
                  "', but caught unknown exception"
                : std::string{msg},
            .expression = "throws<" + std::string{type_name<Exc>()} + ">()",
            .expanded = "caught unknown exception type",
            .location = loc,
            .kind = kind,
        });
        if (kind == failure_kind::requirement) {
            throw abort_test_exception{};
        }
        return false;
    }

    record_failure(assertion_failure{
        .message = msg.empty()
            ? "Expected exception of type '" + std::string{type_name<Exc>()} + "', but none was thrown"
            : std::string{msg},
        .expression = "throws<" + std::string{type_name<Exc>()} + ">()",
        .expanded = "no exception thrown",
        .location = loc,
        .kind = failure_kind::missing_exception,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

template <typename Fn>
bool check_any_throw(Fn&& fn, failure_kind kind, std::string_view msg, source_location loc) {
    try {
        std::invoke(std::forward<Fn>(fn));
    } catch (const abort_test_exception&) {
        throw;
    } catch (const skip_test_exception&) {
        throw;
    } catch (...) {
        record_pass();
        return true;
    }

    record_failure(assertion_failure{
        .message = msg.empty() ? "Expected an exception to be thrown, but none was thrown" : std::string{msg},
        .expression = "any_throw()",
        .expanded = "no exception thrown",
        .location = loc,
        .kind = failure_kind::missing_exception,
    });
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

template <typename Fn>
bool check_no_throw(Fn&& fn, failure_kind kind, std::string_view msg, source_location loc) {
    try {
        std::invoke(std::forward<Fn>(fn));
        record_pass();
        return true;
    } catch (const abort_test_exception&) {
        throw;
    } catch (const skip_test_exception&) {
        throw;
    } catch (const std::exception& ex) {
        record_failure(assertion_failure{
            .message = msg.empty() ? std::string{"Unexpected exception thrown: "} + ex.what() : std::string{msg},
            .expression = "no_throw()",
            .expanded = std::string{"threw: "} + ex.what(),
            .location = loc,
            .kind = kind,
        });
    } catch (...) {
        record_failure(assertion_failure{
            .message = msg.empty() ? "Unexpected unknown exception thrown" : std::string{msg},
            .expression = "no_throw()",
            .expanded = "threw unknown exception",
            .location = loc,
            .kind = kind,
        });
    }
    if (kind == failure_kind::requirement) {
        throw abort_test_exception{};
    }
    return false;
}

} // namespace mtest::detail

export namespace mtest {

inline bool expect(bool condition, string_view message = {}, source_location loc = source_location::current()) {
    return detail::record_assertion(condition, failure_kind::expectation, "condition", message, loc);
}

inline void require(bool condition, string_view message = {}, source_location loc = source_location::current()) {
    detail::record_assertion(condition, failure_kind::requirement, "condition", message, loc);
}

constexpr bool constexpr_expect(
    bool condition,
    string_view expression = {},
    source_location loc = source_location::current()) {
    if consteval {
        if (!condition) {
            detail::constexpr_assertion_failed();
        }
        return condition;
    } else {
        return detail::record_assertion(
            condition,
            failure_kind::expectation,
            expression.empty() ? "constexpr_expect" : expression,
            {},
            loc);
    }
}

template <typename L, typename R>
constexpr bool constexpr_expect_eq(
    const L& lhs,
    const R& rhs,
    string_view expression = {},
    source_location loc = source_location::current()) {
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
        detail::record_failure(assertion_failure{
            .message = {},
            .expression = expression.empty() ? "lhs == rhs" : std::string{expression},
            .expanded = stringify(lhs) + " == " + stringify(rhs),
            .location = loc,
            .kind = failure_kind::expectation,
        });
        return false;
    }
}

template <typename L, typename R>
bool expect_eq(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a == b; }, "==", failure_kind::expectation, msg, loc);
}

template <typename L, typename R>
void require_eq(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a == b; }, "==", failure_kind::requirement, msg, loc);
}

template <typename L, typename R>
bool expect_ne(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a != b; }, "!=", failure_kind::expectation, msg, loc);
}

template <typename L, typename R>
void require_ne(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a != b; }, "!=", failure_kind::requirement, msg, loc);
}

template <typename L, typename R>
bool expect_lt(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a < b; }, "<", failure_kind::expectation, msg, loc);
}

template <typename L, typename R>
void require_lt(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a < b; }, "<", failure_kind::requirement, msg, loc);
}

template <typename L, typename R>
bool expect_le(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a <= b; }, "<=", failure_kind::expectation, msg, loc);
}

template <typename L, typename R>
void require_le(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a <= b; }, "<=", failure_kind::requirement, msg, loc);
}

template <typename L, typename R>
bool expect_gt(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a > b; }, ">", failure_kind::expectation, msg, loc);
}

template <typename L, typename R>
void require_gt(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a > b; }, ">", failure_kind::requirement, msg, loc);
}

template <typename L, typename R>
bool expect_ge(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a >= b; }, ">=", failure_kind::expectation, msg, loc);
}

template <typename L, typename R>
void require_ge(const L& lhs, const R& rhs, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_binary(lhs, rhs, [](const auto& a, const auto& b) { return a >= b; }, ">=", failure_kind::requirement, msg, loc);
}

template <typename L, typename R, typename Tol>
bool expect_near(const L& lhs, const R& rhs, const Tol& tol, string_view msg = {}, source_location loc = source_location::current()) {
    const auto diff = lhs >= rhs ? (lhs - rhs) : (rhs - lhs);
    if (diff <= tol) {
        detail::record_pass();
        return true;
    }
    detail::record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = "|lhs - rhs| <= tolerance",
        .expanded = "|" + stringify(lhs) + " - " + stringify(rhs) + "| == " + stringify(diff) + " (tolerance: " + stringify(tol) + ")",
        .location = loc,
        .kind = failure_kind::expectation,
    });
    return false;
}

template <typename L, typename R, typename Tol>
void require_near(const L& lhs, const R& rhs, const Tol& tol, string_view msg = {}, source_location loc = source_location::current()) {
    if (!expect_near(lhs, rhs, tol, msg, loc)) {
        throw abort_test_exception{};
    }
}

template <typename T, typename M>
    requires matcher<M, T>
bool expect_that(const T& value, const M& m, string_view msg = {}, source_location loc = source_location::current()) {
    if (m.match(value)) {
        detail::record_pass();
        return true;
    }
    detail::record_failure(assertion_failure{
        .message = std::string{msg},
        .expression = "expected value " + m.describe(),
        .expanded = detail::describe_mismatch_for(m, value),
        .location = loc,
        .kind = failure_kind::expectation,
    });
    return false;
}

template <typename T, typename M>
    requires matcher<M, T>
void require_that(const T& value, const M& m, string_view msg = {}, source_location loc = source_location::current()) {
    if (!expect_that(value, m, msg, loc)) {
        throw abort_test_exception{};
    }
}

template <typename Exc = void, typename Fn>
bool expect_throws(Fn&& fn, string_view msg = {}, source_location loc = source_location::current()) {
    if constexpr (std::is_void_v<Exc>) {
        return detail::check_any_throw(std::forward<Fn>(fn), failure_kind::expectation, msg, loc);
    } else {
        return detail::check_throws<Exc>(std::forward<Fn>(fn), failure_kind::expectation, msg, loc);
    }
}

template <typename Exc = void, typename Fn>
void require_throws(Fn&& fn, string_view msg = {}, source_location loc = source_location::current()) {
    if constexpr (std::is_void_v<Exc>) {
        detail::check_any_throw(std::forward<Fn>(fn), failure_kind::requirement, msg, loc);
    } else {
        detail::check_throws<Exc>(std::forward<Fn>(fn), failure_kind::requirement, msg, loc);
    }
}

template <typename Fn>
bool expect_any_throw(Fn&& fn, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_any_throw(std::forward<Fn>(fn), failure_kind::expectation, msg, loc);
}

template <typename Fn>
void require_any_throw(Fn&& fn, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_any_throw(std::forward<Fn>(fn), failure_kind::requirement, msg, loc);
}

template <typename Fn>
bool expect_no_throw(Fn&& fn, string_view msg = {}, source_location loc = source_location::current()) {
    return detail::check_no_throw(std::forward<Fn>(fn), failure_kind::expectation, msg, loc);
}

template <typename Fn>
void require_no_throw(Fn&& fn, string_view msg = {}, source_location loc = source_location::current()) {
    detail::check_no_throw(std::forward<Fn>(fn), failure_kind::requirement, msg, loc);
}

inline void fail(string_view message = "explicit failure", source_location loc = source_location::current()) {
    detail::record_failure(assertion_failure{
        .message = std::string{message},
        .expression = "fail()",
        .expanded = std::string{message},
        .location = loc,
        .kind = failure_kind::custom,
    });
}

[[noreturn]] inline void fatal_fail(string_view message = "explicit fatal failure", source_location loc = source_location::current()) {
    detail::record_failure(assertion_failure{
        .message = std::string{message},
        .expression = "fatal_fail()",
        .expanded = std::string{message},
        .location = loc,
        .kind = failure_kind::requirement,
    });
    throw abort_test_exception{};
}

[[noreturn]] inline void skip(string_view reason = {}, source_location = source_location::current()) {
    throw skip_test_exception{std::string{reason}};
}

} // namespace mtest
