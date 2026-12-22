export module cx_math;

import std;

export namespace cx_math {

struct Mat2 {
    int a{};
    int b{};
    int c{};
    int d{};

    constexpr int determinant() const noexcept {
        return a * d - b * c;
    }

    constexpr int trace() const noexcept {
        return a + d;
    }

    constexpr bool operator==(const Mat2&) const = default;
};

constexpr int factorial(int n) noexcept {
    int result = 1;
    for (int i = 2; i <= n; ++i) {
        result *= i;
    }
    return result;
}

constexpr int fibonacci(int n) noexcept {
    if (n <= 1) {
        return n;
    }
    int prev = 0;
    int curr = 1;
    for (int i = 2; i <= n; ++i) {
        const int next = prev + curr;
        prev = curr;
        curr = next;
    }
    return curr;
}

constexpr int sum_even(std::span<const int> values) noexcept {
    int total = 0;
    for (int v : values) {
        if ((v % 2) == 0) {
            total += v;
        }
    }
    return total;
}

} // namespace cx_math
