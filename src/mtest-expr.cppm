export module mtest:expr;

import std;
import :types;
import :format;

export namespace mtest::detail {

struct expr_result {
    bool passed{false};
    std::string expanded;

    explicit constexpr operator bool() const noexcept {
        return passed;
    }
};

template <typename T>
class expr_lhs_ref {
public:
    constexpr explicit expr_lhs_ref(T val) noexcept : val_(static_cast<T>(val)) {}
    expr_lhs_ref(const expr_lhs_ref&) = delete;
    expr_lhs_ref(expr_lhs_ref&&) = delete;
    expr_lhs_ref& operator=(const expr_lhs_ref&) = delete;
    expr_lhs_ref& operator=(expr_lhs_ref&&) = delete;

    constexpr const auto& value() const noexcept {
        return val_;
    }

    explicit constexpr operator bool() const {
        return static_cast<bool>(val_);
    }

    template <typename R>
    friend expr_result operator==(const expr_lhs_ref& lhs, const R& rhs) {
        const bool ok = static_cast<bool>(lhs.val_ == rhs);
        return expr_result{ok, ok ? std::string{} : stringify(lhs.val_) + " == " + stringify(rhs)};
    }

    template <typename R>
    friend expr_result operator!=(const expr_lhs_ref& lhs, const R& rhs) {
        const bool ok = static_cast<bool>(lhs.val_ != rhs);
        return expr_result{ok, ok ? std::string{} : stringify(lhs.val_) + " != " + stringify(rhs)};
    }

    template <typename R>
    friend expr_result operator<(const expr_lhs_ref& lhs, const R& rhs) {
        const bool ok = static_cast<bool>(lhs.val_ < rhs);
        return expr_result{ok, ok ? std::string{} : stringify(lhs.val_) + " < " + stringify(rhs)};
    }

    template <typename R>
    friend expr_result operator<=(const expr_lhs_ref& lhs, const R& rhs) {
        const bool ok = static_cast<bool>(lhs.val_ <= rhs);
        return expr_result{ok, ok ? std::string{} : stringify(lhs.val_) + " <= " + stringify(rhs)};
    }

    template <typename R>
    friend expr_result operator>(const expr_lhs_ref& lhs, const R& rhs) {
        const bool ok = static_cast<bool>(lhs.val_ > rhs);
        return expr_result{ok, ok ? std::string{} : stringify(lhs.val_) + " > " + stringify(rhs)};
    }

    template <typename R>
    friend expr_result operator>=(const expr_lhs_ref& lhs, const R& rhs) {
        const bool ok = static_cast<bool>(lhs.val_ >= rhs);
        return expr_result{ok, ok ? std::string{} : stringify(lhs.val_) + " >= " + stringify(rhs)};
    }

    template <typename R>
    void operator&(const R&) const {
        static_assert(false, "Parenthesize bitwise '&' expressions inside MTEST_EXPECT / MTEST_REQUIRE");
    }

    template <typename R>
    void operator|(const R&) const {
        static_assert(false, "Parenthesize bitwise '|' expressions inside MTEST_EXPECT / MTEST_REQUIRE");
    }

    template <typename R>
    void operator^(const R&) const {
        static_assert(false, "Parenthesize bitwise '^' expressions inside MTEST_EXPECT / MTEST_REQUIRE");
    }

private:
    T val_;
};

struct expr_lhs {
    template <typename T>
    constexpr expr_lhs_ref<const T&> operator<=(const T& val) const noexcept {
        return expr_lhs_ref<const T&>{val};
    }
};

} // namespace mtest::detail
