// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "sculk/reflection/detail/concepts.hpp"
#include "sculk/reflection/detail/enum.hpp"
#include "sculk/reflection/result.hpp"
#include <cerrno>
#include <charconv>
#include <cstdlib>
#include <limits>

namespace sculk::reflection {

namespace string_utils {

namespace detail {

template <typename T>
    requires(std::is_arithmetic_v<T> && !std::same_as<T, bool>)
constexpr std::expected<T, error_code> parse_number(std::string_view sv) {
    if constexpr (std::is_unsigned_v<T>) {
        if (sv.starts_with('-')) {
            const auto magnitude = sv.substr(1);
            if (magnitude.empty()) return std::unexpected(error_code::invalid_value);
            for (char digit : magnitude)
                if (digit < '0' || digit > '9') return std::unexpected(error_code::invalid_value);
            return std::unexpected(error_code::value_out_of_range);
        }
    }
#if defined(__APPLE__) && (!defined(__ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__) || __ENVIRONMENT_MAC_OS_X_VERSION_MIN_REQUIRED__ < 260000)
    constexpr bool use_c_floating = true;
#else
    constexpr bool use_c_floating = false;
#endif
    if constexpr (std::is_floating_point_v<T> && (use_c_floating || !requires(const char* p, T& value) { std::from_chars(p, p, value); })) {
        std::string input(sv);
        char*       end = nullptr;
        errno           = 0;
        T value{};
        if constexpr (std::same_as<T, float>) value = std::strtof(input.c_str(), &end);
        else if constexpr (std::same_as<T, double>) value = std::strtod(input.c_str(), &end);
        else value = std::strtold(input.c_str(), &end);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic) -- the offset is the input size.
        if (end == input.c_str() || end != input.c_str() + input.size()) return std::unexpected(error_code::invalid_value);
        if (errno == ERANGE) return std::unexpected(error_code::value_out_of_range);
        return value;
    } else {
        if (sv.empty()) return std::unexpected(error_code::invalid_value);
        T value{};
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        auto [end, code] = std::from_chars(sv.data(), sv.data() + sv.size(), value);
        if (code == std::errc::invalid_argument || end != sv.data() + sv.size()) return std::unexpected(error_code::invalid_value);
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        if (code == std::errc::result_out_of_range) return std::unexpected(error_code::value_out_of_range);
        return value;
    }
}

} // namespace detail

/**
 * @brief Convert a complete numeric string to an arithmetic value.
 * @tparam T Arithmetic destination type other than bool.
 * @param sv Text to parse.
 * @return The converted value, or std::nullopt on a reported conversion error,
 * range error or unconsumed input.
 * @note Floating-point parsing uses the C library when from_chars is unavailable;
 * that fallback follows the active C locale.
 */
template <typename T>
    requires(std::is_arithmetic_v<T> && !std::same_as<T, bool>)
constexpr std::optional<T> str_to_num(std::string_view sv) {
    auto result = detail::parse_number<T>(sv);
    if (!result) return std::nullopt;
    return *result;
}

/**
 * @brief Resolve an enum name, optionally accepting an underlying integer.
 * @tparam T Enum type.
 * @tparam IntCast Whether to accept a representable numeric value as a fallback.
 * @param sv Name, flags expression or optional numeric text.
 * @param case_sensitive Whether names must match case exactly; insensitive
 * matching folds ASCII letters.
 * @return The enum value, or std::nullopt if it cannot be resolved.
 * @note Names and flags follow enum_traits<T>.
 */
template <reflection::concepts::is_enum T, bool IntCast = false>
constexpr std::optional<T> str_to_enum(std::string_view sv, bool case_sensitive = false) {
    using RT = std::remove_cvref_t<T>;
    if (auto val = enum_detail::from_name<RT>(sv, case_sensitive)) { return val; }
    if constexpr (IntCast) {
        using U = std::underlying_type_t<RT>;
        if constexpr (std::same_as<U, bool>) {
            if (auto num = str_to_num<unsigned>(sv); num && *num <= 1) { return static_cast<RT>(*num != 0); }
        } else {
            if (auto num = str_to_num<U>(sv)) { return static_cast<RT>(*num); }
        }
    }
    return std::nullopt;
}

/**
 * @brief Format an enum value using its registered or discovered name.
 * @tparam T Enum type.
 * @tparam IntCast Whether to fall back to the underlying numeric value.
 * @param val Value to format.
 * @return Its name or flags expression, a numeric fallback, or std::nullopt.
 */
template <reflection::concepts::is_enum T, bool IntCast = false>
constexpr std::optional<std::string> enum_to_str(T val) {
    if (auto name = enum_detail::to_name(val)) { return name; }
    if constexpr (IntCast) {
        return std::to_string(std::to_underlying(val));
    } else {
        return {};
    }
}

/// @brief Test whether a character is an ASCII uppercase letter.
/// @param c Character to inspect.
/// @return True for 'A' through 'Z'.
constexpr bool is_upper(char c) { return c >= 'A' && c <= 'Z'; }
/// @brief Test whether a character is an ASCII lowercase letter.
/// @param c Character to inspect.
/// @return True for 'a' through 'z'.
constexpr bool is_lower(char c) { return c >= 'a' && c <= 'z'; }
/// @brief Convert an ASCII lowercase letter to uppercase.
/// @param c Character to convert.
/// @return The converted character, or c if it is not ASCII lowercase.
constexpr char to_upper(char c) { return is_lower(c) ? static_cast<char>(c - ('a' - 'A')) : c; }
/// @brief Convert an ASCII uppercase letter to lowercase.
/// @param c Character to convert.
/// @return The converted character, or c if it is not ASCII uppercase.
constexpr char to_lower(char c) { return is_upper(c) ? static_cast<char>(c + ('a' - 'A')) : c; }

/**
 * @brief Convert word boundaries and separators to a lowercase separated name.
 * @param s Input name.
 * @param split Separator to use, defaulting to '-'.
 * @return The converted name.
 * @note Character classification follows the active C locale and operates on bytes.
 */
constexpr std::string to_snake_case(std::string_view s, char split = '-') {
    std::string r{};
    // The loop bounds and explicit neighbor checks keep all subscripts in range.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (size_t i = 0; i < s.size(); ++i) {
        char c        = s[i];
        bool is_upper = std::isupper(static_cast<unsigned char>(c));
        if (c == '-' || c == ' ' || c == '_') { c = split; }
        if (is_upper && i > 0 && !r.empty() && r.back() != split) {
            auto prev = static_cast<unsigned char>(s[i - 1]);
            auto next = (i + 1 < s.size()) ? static_cast<unsigned char>(s[i + 1]) : 0;
            if (std::islower(prev) || (std::isupper(prev) && std::islower(next))) { r.push_back(split); }
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        r += is_upper ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : c;
    }
    return r;
}

/// @brief Convert separator-delimited words to PascalCase.
/// @param s Input name; underscores, hyphens and spaces delimit words.
/// @return The converted name using C-locale byte-wise case conversion.
constexpr std::string to_pascal_case(std::string_view s) {
    std::string r;
    bool        new_word = true;
    for (char c : s) {
        if (c == '_' || c == '-' || c == ' ') {
            new_word = true;
        } else if (new_word) {
            r        += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            new_word  = false;
        } else {
            r += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return r;
}

/// @brief Convert separator-delimited words to camelCase.
/// @param s Input name; underscores, hyphens and spaces delimit words.
/// @return The converted name using C-locale byte-wise case conversion.
constexpr std::string to_camel_case(std::string_view s) {
    std::string r = to_pascal_case(s);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- r is checked for emptiness.
    if (!r.empty()) { r[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(r[0]))); }
    return r;
}

/// @brief Convert each byte to uppercase using the active C locale.
/// @param s Input text.
/// @return The converted string.
constexpr std::string to_upper_case(std::string_view s) {
    std::string r;
    r.reserve(s.size());
    for (unsigned char c : s) { r += static_cast<char>(std::toupper(c)); }
    return r;
}

/// @brief Convert each byte to lowercase using the active C locale.
/// @param s Input text.
/// @return The converted string.
constexpr std::string to_lower_case(std::string_view s) {
    std::string r;
    r.reserve(s.size());
    for (unsigned char c : s) { r += static_cast<char>(std::tolower(c)); }
    return r;
}

} // namespace string_utils

namespace builtin_key_formatter {

/// @brief Field-name formatter that leaves names unchanged.
constexpr auto default_key_formatter = [](std::string_view sv) -> std::string_view { return sv; };
/// @brief Field-name formatter producing lowercase hyphen-separated names.
constexpr auto snake_case_formatter = [](std::string_view sv) -> std::string { return string_utils::to_snake_case(sv); };
/// @brief Field-name formatter producing PascalCase names.
constexpr auto pascal_case_formatter = [](std::string_view sv) -> std::string { return string_utils::to_pascal_case(sv); };
/// @brief Field-name formatter producing camelCase names.
constexpr auto camel_case_formatter = [](std::string_view sv) -> std::string { return string_utils::to_camel_case(sv); };
/// @brief Field-name formatter producing uppercase hyphen-separated names.
constexpr auto upper_case_formatter = [](std::string_view sv) -> std::string { return string_utils::to_upper_case(string_utils::to_snake_case(sv)); };

} // namespace builtin_key_formatter

} // namespace sculk::reflection
