export module sample_math;

import std;

export namespace sample {

struct divide_by_zero_error {};

constexpr int safe_div(int a, int b) {
    if (b == 0) {
        throw divide_by_zero_error{};
    }
    return a / b;
}

constexpr int add(int a, int b) noexcept {
    return a + b;
}

constexpr int factorial(int n) {
    if (n < 0) {
        throw std::invalid_argument("factorial requires non-negative input");
    }
    int result = 1;
    for (int i = 2; i <= n; ++i) {
        result *= i;
    }
    return result;
}

struct point {
    int x{};
    int y{};
    constexpr bool operator==(const point&) const = default;
};

} // namespace sample
