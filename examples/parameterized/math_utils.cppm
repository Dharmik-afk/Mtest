export module math_utils;

import std;

export namespace math_utils {

constexpr int clamp_value(int value, int lo, int hi) noexcept {
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

constexpr bool is_prime(int n) noexcept {
    if (n < 2) {
        return false;
    }
    for (int d = 2; d * d <= n; ++d) {
        if ((n % d) == 0) {
            return false;
        }
    }
    return true;
}

constexpr int gcd(int a, int b) noexcept {
    while (b != 0) {
        const int r = a % b;
        a = b;
        b = r;
    }
    return a < 0 ? -a : a;
}

} // namespace math_utils
