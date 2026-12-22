export module mtest:format;

import std;
import :types;
import :version;

namespace mtest::detail {

template <typename T>
struct IsOptional : std::false_type {};

template <typename T>
struct IsOptional<std::optional<T>> : std::true_type {};

template <typename T>
struct IsExpected : std::false_type {};

template <typename T, typename E>
struct IsExpected<std::expected<T, E>> : std::true_type {};

template <typename T>
struct IsVariant : std::false_type {};

template <typename... Ts>
struct IsVariant<std::variant<Ts...>> : std::true_type {};

template <typename T>
concept TupleLike = requires {
    std::tuple_size<std::remove_cvref_t<T>>::value;
};

inline void append_escaped_char(std::string& out, char c) {
    switch (c) {
    case '\n': out += "\\n"; break;
    case '\r': out += "\\r"; break;
    case '\t': out += "\\t"; break;
    case '\"': out += "\\\""; break;
    case '\\': out += "\\\\"; break;
    default:
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) == 0x7f) {
            out += std::format("\\x{:02x}", static_cast<unsigned int>(static_cast<unsigned char>(c)));
        } else {
            out.push_back(c);
        }
        break;
    }
}

inline std::string quote_string(std::string_view sv) {
    std::string out;
    out.reserve(sv.size() + 2);
    out.push_back('"');
    for (char c : sv) {
        append_escaped_char(out, c);
    }
    out.push_back('"');
    return out;
}

} // namespace mtest::detail

export namespace mtest {

template <typename T>
constexpr std::string_view type_name() noexcept {
    constexpr std::string_view fn = std::source_location::current().function_name();

    // GCC format: "... [with T = <type>; ...]" or "... [with T = <type>]"
    if (const auto gcc_pos = fn.find("[with T = "); gcc_pos != std::string_view::npos) {
        const auto start = gcc_pos + 10;
        const auto rest = fn.substr(start);
        if (const auto semi = rest.find("; "); semi != std::string_view::npos) {
            return rest.substr(0, semi);
        }
        if (const auto end = rest.rfind(']'); end != std::string_view::npos) {
            return rest.substr(0, end);
        }
        return rest;
    }

    // Clang format: "... [T = <type>]"
    if (const auto clang_pos = fn.find("[T = "); clang_pos != std::string_view::npos) {
        const auto start = clang_pos + 5;
        const auto rest = fn.substr(start);
        if (const auto end = rest.rfind(']'); end != std::string_view::npos) {
            return rest.substr(0, end);
        }
        return rest;
    }

    return "unknown";
}

template <typename T>
std::string stringify(const T& value) {
    using U = std::remove_cvref_t<T>;

    if constexpr (std::is_same_v<U, bool>) {
        return value ? "true" : "false";
    } else if constexpr (std::is_same_v<U, std::nullptr_t>) {
        return "nullptr";
    } else if constexpr (std::is_same_v<U, char>) {
        std::string out = "'";
        if (value == '\'') {
            out += "\\'";
        } else {
            detail::append_escaped_char(out, value);
        }
        out.push_back('\'');
        return out;
    } else if constexpr (std::is_same_v<U, const char*> || std::is_same_v<U, char*>) {
        if (value == nullptr) {
            return "nullptr";
        }
        return detail::quote_string(std::string_view(value));
    } else if constexpr (std::is_same_v<U, std::string> || std::is_same_v<U, std::string_view>) {
        return detail::quote_string(value);
    } else if constexpr (std::is_array_v<U> && std::is_same_v<std::remove_extent_t<U>, char>) {
        return detail::quote_string(std::string_view(value));
    } else if constexpr (std::is_same_v<U, Version>) {
        return value.to_string();
    } else if constexpr (detail::IsOptional<U>::value) {
        if (!value.has_value()) {
            return "nullopt";
        }
        return "optional(" + stringify(*value) + ")";
    } else if constexpr (detail::IsExpected<U>::value) {
        if (value.has_value()) {
            if constexpr (std::is_void_v<typename U::value_type>) {
                return "expected(void)";
            } else {
                return "expected(" + stringify(*value) + ")";
            }
        }
        return "unexpected(" + stringify(value.error()) + ")";
    } else if constexpr (detail::IsVariant<U>::value) {
        return std::visit([](const auto& inner) { return "variant(" + stringify(inner) + ")"; }, value);
    } else if constexpr (std::ranges::input_range<const T&>) {
        std::string out = "[";
        std::size_t count = 0;
        constexpr std::size_t max_items = 32;
        for (const auto& elem : value) {
            if (count > 0) {
                out += ", ";
            }
            if (count >= max_items) {
                out += "...";
                break;
            }
            out += stringify(elem);
            ++count;
        }
        out.push_back(']');
        return out;
    } else if constexpr (detail::TupleLike<U>) {
        std::string out = "(";
        std::apply(
            [&out](const auto&... elems) {
                std::size_t idx = 0;
                ((out += (idx++ > 0 ? ", " : "") + stringify(elems)), ...);
            },
            value);
        out.push_back(')');
        return out;
    } else if constexpr (std::is_enum_v<U>) {
        return std::format("{}({})", type_name<U>(), static_cast<std::underlying_type_t<U>>(value));
    } else if constexpr (std::formattable<U, char>) {
        return std::format("{}", value);
    } else if constexpr (std::is_pointer_v<U>) {
        if (value == nullptr) {
            return "nullptr";
        }
        return std::format("0x{:x}", reinterpret_cast<std::uintptr_t>(value));
    } else {
        return std::string{"{unprintable:"} + std::string{type_name<U>()} + "}";
    }
}

} // namespace mtest

export namespace mtest::detail {

inline std::string escape_json(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                out += std::format("\\u{:04x}", static_cast<unsigned int>(static_cast<unsigned char>(c)));
            } else {
                out.push_back(c);
            }
            break;
        }
    }
    return out;
}

inline std::string escape_xml(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out.push_back(c); break;
        }
    }
    return out;
}

inline std::string format_duration(std::chrono::nanoseconds ns) {
    const double ms = static_cast<double>(ns.count()) / 1'000'000.0;
    if (ms < 1.0) {
        const double us = static_cast<double>(ns.count()) / 1'000.0;
        return std::format("{:.1f} us", us);
    }
    if (ms < 1000.0) {
        return std::format("{:.2f} ms", ms);
    }
    return std::format("{:.3f} s", ms / 1000.0);
}

inline std::string style(std::string_view text, std::string_view ansi_code, bool enabled) {
    if (!enabled) {
        return std::string{text};
    }
    std::string out;
    out.reserve(ansi_code.size() + text.size() + 4);
    out += ansi_code;
    out += text;
    out += "\033[0m";
    return out;
}

} // namespace mtest::detail
