export module semver;

import std;

export namespace semver {

enum class ParseError {
    empty_input,
    missing_component,
    invalid_number,
    unexpected_trailing,
};

struct SemVer {
    int major{};
    int minor{};
    int patch{};
    std::string prerelease;

    constexpr auto operator<=>(const SemVer&) const = default;
};

namespace detail {

constexpr std::optional<int> parse_uint(std::string_view sv) noexcept {
    if (sv.empty()) {
        return std::nullopt;
    }
    if (sv.size() > 1 && sv.front() == '0') {
        return std::nullopt;
    }
    int value = 0;
    for (char c : sv) {
        if (c < '0' || c > '9') {
            return std::nullopt;
        }
        value = value * 10 + (c - '0');
    }
    return value;
}

} // namespace detail

constexpr std::expected<SemVer, ParseError> parse(std::string_view input) {
    if (input.empty()) {
        return std::unexpected(ParseError::empty_input);
    }

    std::string_view core = input;
    std::string_view prerelease;
    if (const auto dash = input.find('-'); dash != std::string_view::npos) {
        core = input.substr(0, dash);
        prerelease = input.substr(dash + 1);
        if (prerelease.empty()) {
            return std::unexpected(ParseError::unexpected_trailing);
        }
    }

    const auto dot1 = core.find('.');
    if (dot1 == std::string_view::npos) {
        return std::unexpected(ParseError::missing_component);
    }
    const auto dot2 = core.find('.', dot1 + 1);
    if (dot2 == std::string_view::npos) {
        return std::unexpected(ParseError::missing_component);
    }
    if (core.find('.', dot2 + 1) != std::string_view::npos) {
        return std::unexpected(ParseError::unexpected_trailing);
    }

    const auto maj = detail::parse_uint(core.substr(0, dot1));
    const auto min = detail::parse_uint(core.substr(dot1 + 1, dot2 - dot1 - 1));
    const auto pat = detail::parse_uint(core.substr(dot2 + 1));
    if (!maj || !min || !pat) {
        return std::unexpected(ParseError::invalid_number);
    }

    return SemVer{*maj, *min, *pat, std::string{prerelease}};
}

constexpr std::optional<int> major_if_stable(const SemVer& v) noexcept {
    if (v.major >= 1 && v.prerelease.empty()) {
        return v.major;
    }
    return std::nullopt;
}

} // namespace semver
