// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this file,
// You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace sculk::reflection {

struct enum_defaults {
    static constexpr int  min      = -128;
    static constexpr int  max      = 127;
    static constexpr bool is_flags = false;
};

template <typename E>
struct enum_traits : enum_defaults {};

namespace enum_detail {

constexpr bool equal_name(std::string_view left, std::string_view right, bool case_sensitive) {
    if (left.size() != right.size()) { return false; }
    // Both views have the same size, and i is bounded by that size.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (std::size_t i = 0; i < left.size(); ++i) {
        auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + ('a' - 'A')) : c; };
        if (case_sensitive ? left[i] != right[i] : lower(left[i]) != lower(right[i])) { return false; }
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return true;
}

template <auto V>
consteval std::string_view enumerator_name() {
#if defined(__clang__) || defined(__GNUC__)
    constexpr std::string_view signature = __PRETTY_FUNCTION__;
    constexpr auto             start     = signature.find("V = ");
    static_assert(start != std::string_view::npos, "Unsupported compiler enum signature");
    constexpr auto begin = start + 4;
    constexpr auto end   = signature.find_first_of(";]", begin);
#elif defined(_MSC_VER)
    constexpr std::string_view signature = __FUNCSIG__;
    constexpr auto             start     = signature.find("enumerator_name<");
    static_assert(start != std::string_view::npos, "Unsupported compiler enum signature");
    constexpr auto begin = start + sizeof("enumerator_name<") - 1;
    constexpr auto end   = signature.find(">(void)", begin);
#else
    static_assert(V != V, "Automatic enum name extraction requires MSVC, Clang, or GCC; register explicit entries instead");
    return {};
#endif
#if defined(__clang__) || defined(__GNUC__) || defined(_MSC_VER)
    static_assert(end != std::string_view::npos, "Unsupported compiler enum signature");
    auto name = signature.substr(begin, end - begin);
    auto sep  = name.rfind("::");
    if (sep != std::string_view::npos) { name.remove_prefix(sep + 2); }
    if (name.empty() || !((name.front() >= 'a' && name.front() <= 'z') || (name.front() >= 'A' && name.front() <= 'Z') || name.front() == '_')) {
        return {};
    }
    for (char c : name) {
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) { return {}; }
    }
    return name;
#endif
}

template <typename U, auto I>
consteval bool in_range() {
    if constexpr (std::is_signed_v<decltype(I)> && std::is_signed_v<U>) {
        return I >= static_cast<std::int64_t>(std::numeric_limits<U>::min()) && I <= static_cast<std::int64_t>(std::numeric_limits<U>::max());
    } else if constexpr (std::is_signed_v<decltype(I)>) {
        return I >= 0 && static_cast<std::uint64_t>(I) <= static_cast<std::uint64_t>(std::numeric_limits<U>::max());
    } else {
        return I <= static_cast<std::uint64_t>(std::numeric_limits<U>::max());
    }
}

template <typename E, auto I>
consteval auto entry() -> std::pair<E, std::string_view> {
    using U = std::underlying_type_t<E>;
    if constexpr (in_range<U, I>()) {
#if defined(__clang__) && __clang_major__ >= 16
        // Probe names without an out-of-range enum cast; only named values are converted below.
        constexpr auto name = enumerator_name<__builtin_bit_cast(E, static_cast<U>(I))>();
        if constexpr (!name.empty()) { return {static_cast<E>(I), name}; }
#else
        if constexpr (requires { typename std::integral_constant<E, static_cast<E>(I)>; }) {
            return {static_cast<E>(I), enumerator_name<static_cast<E>(I)>()};
        }
#endif
    }
    return {};
}

template <typename E, std::size_t... I>
consteval auto scanned_entries(std::index_sequence<I...>) {
    return std::array{entry<E, static_cast<std::int64_t>(enum_traits<E>::min) + static_cast<std::int64_t>(I)>()...};
}

template <typename E, std::size_t... I>
consteval auto flag_entries(std::index_sequence<I...>) {
    using U = std::underlying_type_t<E>;
    if constexpr (std::is_signed_v<U>) {
        return std::array{entry<E, 0>(), entry<E, (std::uint64_t{1} << I)>()..., entry<E, std::numeric_limits<U>::min()>()};
    } else {
        return std::array{entry<E, 0>(), entry<E, (std::uint64_t{1} << I)>()...};
    }
}

template <typename E>
consteval auto automatic_entries() {
    if constexpr (enum_traits<E>::is_flags) {
        using U = std::underlying_type_t<E>;
        static_assert(std::numeric_limits<U>::digits <= 64, "Automatic enum flags support at most 64 value bits");
        return flag_entries<E>(std::make_index_sequence<std::numeric_limits<U>::digits>{});
    } else {
        static_assert(enum_traits<E>::min <= enum_traits<E>::max, "Invalid enum scan range");
        constexpr auto count = static_cast<std::size_t>(static_cast<std::int64_t>(enum_traits<E>::max) - enum_traits<E>::min + 1);
        return scanned_entries<E>(std::make_index_sequence<count>{});
    }
}

template <typename E>
consteval auto entries() {
    if constexpr (requires { enum_traits<E>::entries; }) {
#if !defined(__clang__) && !defined(__GNUC__) && !defined(_MSC_VER)
        return enum_traits<E>::entries;
#else
        constexpr auto&                                                                  registered = enum_traits<E>::entries;
        constexpr auto                                                                   automatic  = automatic_entries<E>();
        std::array<std::pair<E, std::string_view>, registered.size() + automatic.size()> result{};
        auto                                                                             output = result.begin();
        for (const auto& value : registered) { *output++ = value; }
        for (const auto& value : automatic) {
            if (value.second.empty()) { continue; }
            bool shadowed = false;
            for (const auto& explicit_value : registered) {
                if (value.first == explicit_value.first || equal_name(value.second, explicit_value.second, false)) {
                    shadowed = true;
                    break;
                }
            }
            if (!shadowed) { *output++ = value; }
        }
        return result;
#endif
    } else {
        return automatic_entries<E>();
    }
}

template <typename E>
consteval bool valid_entries() {
    if constexpr (requires { enum_traits<E>::entries; }) {
        constexpr auto& values = enum_traits<E>::entries;
        for (auto current = values.begin(); current != values.end(); ++current) {
            if (current->second.empty() || (enum_traits<E>::is_flags && current->second.find('|') != std::string_view::npos)) { return false; }
            for (auto previous = values.begin(); previous != current; ++previous) {
                if (current->first == previous->first || current->second == previous->second) { return false; }
            }
        }
    }
    return true;
}

template <typename E>
inline constexpr auto entries_v = [] {
    static_assert(valid_entries<E>(), "Enum entries must have unique values and nonempty, unique names without flag separators");
    return entries<E>();
}();

template <typename E>
using unsigned_underlying_t =
    std::make_unsigned_t<std::conditional_t<std::is_same_v<std::underlying_type_t<E>, bool>, unsigned char, std::underlying_type_t<E>>>;

template <typename E>
constexpr std::optional<E> from_name(std::string_view name, bool case_sensitive) {
    for (const auto& [value, candidate] : entries_v<E>) {
        if (!candidate.empty() && equal_name(candidate, name, case_sensitive)) { return value; }
    }
    if constexpr (enum_traits<E>::is_flags) {
        using U = unsigned_underlying_t<E>;
        U result{};
        while (!name.empty()) {
            const auto separator = name.find('|');
            const auto part      = name.substr(0, separator);
            bool       found     = false;
            for (const auto& [value, candidate] : entries_v<E>) {
                if (!candidate.empty() && equal_name(candidate, part, case_sensitive)) {
                    result |= static_cast<U>(value);
                    found   = true;
                    break;
                }
            }
            if (!found || (separator != std::string_view::npos && separator + 1 == name.size())) { return std::nullopt; }
            if (separator == std::string_view::npos) { break; }
            name.remove_prefix(separator + 1);
        }
        if (result != 0) { return static_cast<E>(result); }
    }
    return std::nullopt;
}

template <typename E>
constexpr std::optional<std::string> to_name(E value) {
    for (const auto& [entry_value, name] : entries_v<E>) {
        if (!name.empty() && entry_value == value) { return std::string(name); }
    }
    if constexpr (enum_traits<E>::is_flags) {
        using U               = unsigned_underlying_t<E>;
        U           remaining = static_cast<U>(value);
        std::string result;
        for (const auto& [entry_value, name] : entries_v<E>) {
            const auto bits = static_cast<U>(entry_value);
            if (!name.empty() && bits != 0 && (bits & (bits - 1)) == 0 && (remaining & bits) == bits) {
                if (!result.empty()) { result += '|'; }
                result    += name;
                remaining &= ~bits;
            }
        }
        if (!result.empty() && remaining == 0) { return result; }
    }
    return std::nullopt;
}

} // namespace enum_detail
} // namespace sculk::reflection
