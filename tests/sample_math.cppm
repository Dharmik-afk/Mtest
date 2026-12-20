export module sample_math;

import std;

export namespace sample {

struct DivideByZeroError {};

constexpr int safe_div(int a, int b) {
    if (b == 0) {
        throw DivideByZeroError{};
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

struct Point {
    int x{};
    int y{};
    constexpr bool operator==(const Point&) const = default;
};

} // namespace sample
