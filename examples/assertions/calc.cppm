export module calc;

import std;

export namespace calc {

constexpr int multiply(int a, int b) noexcept {
    return a * b;
}

inline int safe_divide(int numerator, int denominator) {
    if (denominator == 0) {
        throw std::domain_error("division by zero");
    }
    return numerator / denominator;
}

inline int parse_positive(std::string_view text) {
    int val = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), val);
    if (ec != std::errc{} || ptr != text.data() + text.size() || val <= 0) {
        throw std::invalid_argument("expected a positive integer");
    }
    return val;
}

inline double hypotenuse(double a, double b) noexcept {
    return std::hypot(a, b);
}

} // namespace calc
