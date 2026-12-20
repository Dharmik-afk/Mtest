export module mtest:expr;

import std;
import :types;
import :format;

export namespace mtest::detail {

struct ExprResult {
    bool passed{false};
    std::string expanded;

    explicit constexpr operator bool() const noexcept {
        return passed;
    }
};

template <typename L, typename R>
constexpr ExprResult make_expr_result(bool ok, const L& lhs, const R& rhs, std::string_view op) {
    if consteval {
        return ExprResult{ok, {}};
    } else {
        if (ok) {
            return ExprResult{true, {}};
        }
        return ExprResult{false, stringify(lhs) + " " + std::string{op} + " " + stringify(rhs)};
    }
}

template <typename T>
class ExprLhsRef {
public:
    constexpr explicit ExprLhsRef(T val) noexcept : val_(static_cast<T>(val)) {}
    ExprLhsRef(const ExprLhsRef&) = delete;
    ExprLhsRef(ExprLhsRef&&) = delete;
    ExprLhsRef& operator=(const ExprLhsRef&) = delete;
    ExprLhsRef& operator=(ExprLhsRef&&) = delete;

    constexpr const auto& value() const noexcept {
        return val_;
    }

    explicit constexpr operator bool() const {
        return static_cast<bool>(val_);
    }

    template <typename R>
    friend constexpr ExprResult operator==(const ExprLhsRef& lhs, const R& rhs) {
        return make_expr_result(static_cast<bool>(lhs.val_ == rhs), lhs.val_, rhs, "==");
    }

    template <typename R>
    friend constexpr ExprResult operator!=(const ExprLhsRef& lhs, const R& rhs) {
        return make_expr_result(static_cast<bool>(lhs.val_ != rhs), lhs.val_, rhs, "!=");
    }

    template <typename R>
    friend constexpr ExprResult operator<(const ExprLhsRef& lhs, const R& rhs) {
        return make_expr_result(static_cast<bool>(lhs.val_ < rhs), lhs.val_, rhs, "<");
    }

    template <typename R>
    friend constexpr ExprResult operator<=(const ExprLhsRef& lhs, const R& rhs) {
        return make_expr_result(static_cast<bool>(lhs.val_ <= rhs), lhs.val_, rhs, "<=");
    }

    template <typename R>
    friend constexpr ExprResult operator>(const ExprLhsRef& lhs, const R& rhs) {
        return make_expr_result(static_cast<bool>(lhs.val_ > rhs), lhs.val_, rhs, ">");
    }

    template <typename R>
    friend constexpr ExprResult operator>=(const ExprLhsRef& lhs, const R& rhs) {
        return make_expr_result(static_cast<bool>(lhs.val_ >= rhs), lhs.val_, rhs, ">=");
    }

    template <typename R>
    void operator&(const R&) const {
        static_assert(false, "Parenthesize bitwise '&' expressions inside EXPECT / REQUIRE");
    }

    template <typename R>
    void operator|(const R&) const {
        static_assert(false, "Parenthesize bitwise '|' expressions inside EXPECT / REQUIRE");
    }

    template <typename R>
    void operator^(const R&) const {
        static_assert(false, "Parenthesize bitwise '^' expressions inside EXPECT / REQUIRE");
    }

private:
    T val_;
};

struct ExprLhs {
    template <typename T>
    constexpr ExprLhsRef<const T&> operator<=(const T& val) const noexcept {
        return ExprLhsRef<const T&>{val};
    }
};

} // namespace mtest::detail
