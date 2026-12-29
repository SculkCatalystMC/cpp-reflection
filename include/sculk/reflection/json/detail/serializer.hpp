// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/annotated.hpp"
#include "sculk/reflection/detail/enum.hpp"
#include "sculk/reflection/dispatcher.hpp"
#include "sculk/reflection/ranged.hpp"
#include "sculk/reflection/utils/string_utils.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace sculk::reflection::json {

/// Specialize for a user type with one matching to_*/from_* pair.
template <typename T>
struct serializer {};

namespace detail {

template <typename T>
struct annotated_traits : std::false_type {};
template <typename T, fixed_string... C>
struct annotated_traits<annotated<T, C...>> : std::true_type {};
template <typename T>
struct ranged_traits : std::false_type {};
template <typename T, fixed_number<T> Min, fixed_number<T> Max>
struct ranged_traits<ranged<T, Min, Max>> : std::true_type {};
template <typename T>
struct dispatcher_traits : std::false_type {};
template <typename T, typename L, bool CallInit>
struct dispatcher_traits<dispatcher<T, L, CallInit>> : std::true_type {};

template <typename T>
concept custom_boolean = requires(const T& value, bool input) {
    { serializer<T>::to_boolean(value) } -> std::convertible_to<bool>;
    { serializer<T>::from_boolean(input) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
concept custom_signed = requires(const T& value, std::int64_t input) {
    { serializer<T>::to_signed(value) } -> std::convertible_to<std::int64_t>;
    { serializer<T>::from_signed(input) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
concept custom_unsigned = requires(const T& value, std::uint64_t input) {
    { serializer<T>::to_unsigned(value) } -> std::convertible_to<std::uint64_t>;
    { serializer<T>::from_unsigned(input) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
concept custom_float = requires(const T& value, long double input) {
    { serializer<T>::to_float(value) } -> std::convertible_to<long double>;
    { serializer<T>::from_float(input) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
concept custom_string = requires(const T& value, std::string_view input) {
    { serializer<T>::to_string(value) } -> std::convertible_to<std::string>;
    { serializer<T>::from_string(input) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
concept custom_number = requires(const T& value, std::string_view input) {
    { serializer<T>::to_any_number(value) } -> std::convertible_to<std::string>;
    { serializer<T>::from_any_number(input) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
concept custom_array = requires(const T& value) {
    serializer<T>::to_array(value);
    { serializer<T>::from_array(serializer<T>::to_array(value)) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
concept custom_object = requires(const T& value) {
    serializer<T>::to_object(value);
    { serializer<T>::from_object(serializer<T>::to_object(value)) } -> std::convertible_to<std::optional<T>>;
};
template <typename T>
inline constexpr int custom_count = int(custom_boolean<T>) + int(custom_signed<T>) + int(custom_unsigned<T>) + int(custom_float<T>)
                                  + int(custom_string<T>) + int(custom_number<T>) + int(custom_array<T>) + int(custom_object<T>);

template <typename>
struct serializer_argument;
template <typename R, typename A>
struct serializer_argument<R (*)(A)> {
    using type = std::remove_cvref_t<A>;
};
template <typename R, typename A>
struct serializer_argument<R (*)(A) noexcept> : serializer_argument<R (*)(A)> {};
template <typename F>
using serializer_argument_t = typename serializer_argument<F>::type;

template <typename T>
concept associative = requires(T& value) {
    typename T::key_type;
    typename T::mapped_type;
    typename T::value_type;
    value.begin();
    value.end();
    value.clear();
} && (requires(T& value, typename T::key_type key) {
          { value.try_emplace(std::move(key)).second } -> std::convertible_to<bool>;
      }
      || requires(T& value, typename T::key_type key, typename T::mapped_type mapped) {
             { value.emplace(std::move(key), std::move(mapped)).second } -> std::convertible_to<bool>;
         });
template <typename T>
concept mutable_sequence = !associative<T> && requires(T& value, typename T::value_type item) {
    value.begin();
    value.end();
    value.clear();
} && (requires(T& value, typename T::value_type item) { value.push_back(std::move(item)); }
      || requires(T& value, typename T::value_type item) { value.insert(std::move(item)); }
      || requires(T& value, typename T::value_type item) { value.insert_after(value.before_begin(), std::move(item)); });

template <typename T>
T empty_like(const T& value) {
    if constexpr (requires { T(value.key_comp(), value.get_allocator()); }) return T(value.key_comp(), value.get_allocator());
    else if constexpr (requires { T(0, value.hash_function(), value.key_eq(), value.get_allocator()); })
        return T(0, value.hash_function(), value.key_eq(), value.get_allocator());
    else if constexpr (requires { T(value.get_allocator()); }) return T(value.get_allocator());
    else if constexpr (std::default_initializable<T>) return T{};
    else {
        T result = value;
        result.clear();
        return result;
    }
}

template <typename T>
auto sequence_cursor(T& value) {
    if constexpr (requires { value.before_begin(); }) return value.before_begin();
    else return value.end();
}

template <typename T, typename Cursor>
void append_sequence(T& value, Cursor& cursor, typename T::value_type element) {
    if constexpr (requires { value.insert_after(cursor, std::move(element)); }) cursor = value.insert_after(cursor, std::move(element));
    else if constexpr (requires { value.push_back(std::move(element)); }) value.push_back(std::move(element));
    else value.insert(std::move(element));
}

template <typename T>
concept string_convertible = std::is_constructible_v<std::string, const T&>
                          && (std::is_constructible_v<T, std::string> || (std::default_initializable<T> && std::is_assignable_v<T&, std::string>))
                          && !std::same_as<T, std::string_view>;

template <typename T>
std::expected<std::string, std::string> key_to_string(const T& key) {
    static_assert(custom_count<T> <= 1, "JSON serializer must define at most one conversion pair");
    if constexpr (custom_string<T>) return serializer<T>::to_string(key);
    else if constexpr (string_convertible<T>) return std::string(key);
    else if constexpr (std::same_as<T, bool>) return std::string(key ? "true" : "false");
    else if constexpr (std::is_arithmetic_v<T>) {
        if constexpr (std::is_floating_point_v<T>) {
            if (!std::isfinite(key)) return std::unexpected("non-finite map key");
        }
        // to_chars initializes every byte in the returned range.
        std::array<char, 128> buffer; // NOLINT(cppcoreguidelines-pro-type-member-init)
        // std::to_chars requires a pointer range over this bounded buffer.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), key);
        if (error != std::errc{}) return std::unexpected("cannot format map key");
        return std::string(buffer.data(), end);
    } else if constexpr (std::is_enum_v<T>) {
        if (auto name = enum_detail::to_name(key)) return *name;
        return std::to_string(std::to_underlying(key));
    } else {
        static_assert(!sizeof(T), "JSON map keys must be bidirectionally string-convertible");
    }
}

template <typename T>
std::optional<T> string_to_key(std::string_view text, bool case_sensitive) {
    static_assert(custom_count<T> <= 1, "JSON serializer must define at most one conversion pair");
    if constexpr (custom_string<T>) return serializer<T>::from_string(text);
    else if constexpr (string_convertible<T>) {
        if constexpr (std::is_constructible_v<T, std::string>) return T(std::string(text));
        else {
            T value{};
            value = std::string(text);
            return value;
        }
    } else if constexpr (std::same_as<T, bool>) {
        if (text == "true") return true;
        if (text == "false") return false;
        return std::nullopt;
    } else if constexpr (std::is_arithmetic_v<T>) {
        if (text.empty()) return std::nullopt;
        T value{};
        // std::from_chars requires a pointer range over the input view.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        const auto* end            = text.data() + text.size();
        const auto [parsed, error] = std::from_chars(text.data(), end, value);
        if (error != std::errc{} || parsed != end) return std::nullopt;
        if constexpr (std::is_floating_point_v<T>) {
            if (!std::isfinite(value)) return std::nullopt;
        }
        return value;
    } else if constexpr (std::is_enum_v<T>) {
        if (text.empty()) return std::nullopt;
        return string_utils::str_to_enum<T, true>(text, case_sensitive);
    } else {
        static_assert(!sizeof(T), "JSON map keys must be bidirectionally string-convertible");
    }
}

} // namespace detail
} // namespace sculk::reflection::json
