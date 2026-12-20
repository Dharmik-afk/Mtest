export module calc;

import std;

export namespace calc {

constexpr int multiply(int a, int b) noexcept {
    return a * b;
}

inline int parse_positive(std::string_view text) {
    int val = 0;
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), val);
    if (ec != std::errc{} || ptr != text.data() + text.size() || val <= 0) {
        throw std::invalid_argument("expected a positive integer");
    }
    return val;
}

} // namespace calc
