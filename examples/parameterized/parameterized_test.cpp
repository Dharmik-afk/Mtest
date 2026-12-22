import mtest;
import math_utils;
import std;

using namespace mtest;

namespace {

const Suite parameterized_suite("parameterized_example", "[parameterized]", [] {
    parameterized("primes via initializer_list", "[primes]", {2, 3, 5, 7, 11, 13}, [](int p) {
        expect(math_utils::is_prime(p));
    });

    parameterized(
        "even composites via std::array range",
        std::array{4, 6, 8, 9, 10, 12},
        [](int n) {
            expect(!math_utils::is_prime(n));
        });

    parameterized(
        "clamp_value via tuple unpacking",
        "[clamp]",
        {std::tuple{-5, 0, 10, 0},
         std::tuple{0, 0, 10, 0},
         std::tuple{5, 0, 10, 5},
         std::tuple{25, 0, 10, 10}},
        [](int value, int lo, int hi, int expected) {
            expect_eq(math_utils::clamp_value(value, lo, hi), expected);
        });

    parameterized(
        "gcd via vector of tuples",
        std::vector<std::tuple<int, int, int>>{
            {12, 8, 4},
            {21, 14, 7},
            {17, 13, 1},
            {0, 9, 9},
        },
        [](int a, int b, int expected) {
            expect_eq(math_utils::gcd(a, b), expected);
        });

    parameterized(
        "heterogeneous tuple cases",
        std::tuple{42, 3.5, std::string_view{"ok"}},
        [](const auto& value) {
            expect(!stringify(value).empty());
        });
});

} // namespace
