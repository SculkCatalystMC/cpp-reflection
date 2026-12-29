// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/jsonc/detail/serializer.hpp"
#include "sculk/reflection/ranged.hpp"
#include <array>
#include <concepts>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace sculk::reflection {

template <size_t N>
struct fixed_string;

template <typename T, fixed_string AliasName>
class renamed;

namespace jsonc::traits {

template <typename T>
constexpr bool always_false_v = false;

template <typename T>
constexpr bool is_renamed_v = requires {
    // Both static and instance view() implementations are supported.
    { std::declval<const T>().view() } -> std::convertible_to<std::string_view>; // NOLINT(readability-static-accessed-through-instance)
    typename std::remove_cvref_t<T>::value_type;
};

template <typename T>
constexpr bool is_annotated_v = requires {
    { std::declval<const T>().get_comments() } -> std::convertible_to<std::vector<std::string>>;
    typename std::remove_cvref_t<T>::value_type;
};

template <typename>
struct is_ranged_t : std::false_type {};

template <typename T, fixed_number<T> Min, fixed_number<T> Max>
struct is_ranged_t<ranged<T, Min, Max>> : std::true_type {};

template <typename T>
constexpr bool is_ranged_v = is_ranged_t<T>::value;

template <typename T>
constexpr bool is_optional_v = requires(T o) {
    o.value();
    o.has_value();
    o.operator*();
    typename std::remove_cvref_t<T>::value_type;
};

template <typename T>
constexpr bool is_range_loopable_v = std::is_bounded_array_v<std::remove_cvref_t<T>> || requires(T t) {
    t.begin();
    t.end();
};

template <typename T>
constexpr bool is_tuple_like_v = requires(T t) {
    std::tuple_size<std::remove_cvref_t<T>>::value;
    []<std::size_t... I>(T&& t, std::index_sequence<I...>) {
        ((void)std::get<I>(std::forward<T>(t)), ...);
    }(std::forward<T>(t), std::make_index_sequence<std::tuple_size<std::remove_cvref_t<T>>::value>{});
};

namespace {

template <typename T>
constexpr bool has_push_back_method_v = requires {
    { std::declval<T>().emplace_back() } -> std::same_as<typename std::remove_cvref_t<T>::value_type&>;
};

template <typename T>
constexpr bool has_insert_method_v = requires(typename std::remove_cvref_t<T>::value_type&& v) { std::declval<T>().insert(v); };

} // namespace

template <typename T>
constexpr bool is_array_like_v = is_range_loopable_v<T> && (has_push_back_method_v<T> || has_insert_method_v<T>)
                              && !requires { typename std::remove_cvref_t<T>::mapped_type; } && requires { std::declval<T>().clear(); };

template <typename T>
constexpr bool is_dispatcher_v = requires(T t) {
    typename std::remove_cvref_t<T>::storage_type;
    typename std::remove_cvref_t<T>::listener_type;
    t.call();
};

template <typename T>
constexpr bool is_variant_v = requires { typename std::variant_size<std::remove_cvref_t<T>>::type; };

template <typename T>
constexpr bool is_jsonc_object_v = requires {
    typename std::remove_cvref_t<T>::jsonc_type;
    typename std::remove_cvref_t<T>::map_type;
};

template <typename T>
constexpr bool is_associative_v = !is_jsonc_object_v<T> && traits::is_range_loopable_v<T> && requires {
    typename std::remove_cvref_t<T>::key_type;
    typename std::remove_cvref_t<T>::mapped_type;
    std::declval<std::remove_reference_t<T>&>().clear();
};

template <typename T>
constexpr bool is_jsonc_array_v =
    requires { typename std::remove_cvref_t<T>::jsonc_type; } && !requires { typename std::remove_cvref_t<T>::map_type; };

template <typename T>
constexpr bool is_jsonc_variant_v = requires {
    typename std::remove_cvref_t<T>::type_variant;
    typename std::remove_cvref_t<T>::object_type;
    typename std::remove_cvref_t<T>::array_type;
};

template <typename T>
constexpr bool is_boolean_serializable_v = requires(const T& t, bool b) {
    { sculk::reflection::jsonc::serializer<T>::to_boolean(t) } -> std::convertible_to<bool>;
    { sculk::reflection::jsonc::serializer<T>::from_boolean(b) } -> std::convertible_to<std::optional<T>>;
};

template <typename T>
constexpr bool is_signed_serializable_v = requires(const T& t, std::int64_t n) {
    { sculk::reflection::jsonc::serializer<T>::to_signed(t) } -> std::convertible_to<std::int64_t>;
    { sculk::reflection::jsonc::serializer<T>::from_signed(n) } -> std::convertible_to<std::optional<T>>;
};

template <typename T>
constexpr bool is_unsigned_serializable_v = requires(const T& t, std::uint64_t n) {
    { sculk::reflection::jsonc::serializer<T>::to_unsigned(t) } -> std::convertible_to<std::uint64_t>;
    { sculk::reflection::jsonc::serializer<T>::from_unsigned(n) } -> std::convertible_to<std::optional<T>>;
};

template <typename T>
constexpr bool is_float_serializable_v = requires(const T& t, long double n) {
    { sculk::reflection::jsonc::serializer<T>::to_float(t) } -> std::convertible_to<long double>;
    { sculk::reflection::jsonc::serializer<T>::from_float(n) } -> std::convertible_to<std::optional<T>>;
};

template <typename T>
constexpr bool is_string_serializable_v = requires(const T& t, std::string_view sv) {
    { sculk::reflection::jsonc::serializer<T>::to_string(t) } -> std::convertible_to<std::string>;
    { sculk::reflection::jsonc::serializer<T>::from_string(sv) } -> std::convertible_to<std::optional<T>>;
};

template <typename T, bool O, bool A>
constexpr bool is_object_serializable_v = requires(const T& t, const jsonc::detail::basic_jsonc<O, A>::object_type& o) {
    { sculk::reflection::jsonc::serializer<T>::to_object(t) } -> std::convertible_to<typename jsonc::detail::basic_jsonc<O, A>::object_type>;
    { sculk::reflection::jsonc::serializer<T>::from_object(o) } -> std::convertible_to<std::optional<T>>;
};

template <typename T, bool O, bool A>
constexpr bool is_array_serializable_v = requires(const T& t, const jsonc::detail::basic_jsonc<O, A>::array_type& a) {
    { sculk::reflection::jsonc::serializer<T>::to_array(t) } -> std::convertible_to<typename jsonc::detail::basic_jsonc<O, A>::array_type>;
    { sculk::reflection::jsonc::serializer<T>::from_array(a) } -> std::convertible_to<std::optional<T>>;
};

template <typename T>
constexpr bool is_high_precision_serializable_v = requires(const T& t, std::string_view n) {
    { sculk::reflection::jsonc::serializer<T>::to_any_number(t) } -> std::convertible_to<std::string>;
    { sculk::reflection::jsonc::serializer<T>::from_any_number(n) } -> std::convertible_to<std::optional<T>>;
};

template <typename T>
constexpr bool is_string_convertible_v =
    std::is_constructible_v<std::string, const T&> && std::is_assignable_v<T&, std::string> && !std::same_as<T, std::string_view>;

template <typename T, bool O, bool A>
constexpr int serializer_conversion_count_v =
    int(is_boolean_serializable_v<T>) + int(is_signed_serializable_v<T>) + int(is_unsigned_serializable_v<T>) + int(is_float_serializable_v<T>)
    + int(is_string_serializable_v<T>) + int(is_object_serializable_v<T, O, A>) + int(is_array_serializable_v<T, O, A>)
    + int(is_high_precision_serializable_v<T>);

template <typename T, bool O, bool A>
constexpr bool is_boolean_type_v = is_boolean_serializable_v<T> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_signed_type_v = is_signed_serializable_v<T> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_unsigned_type_v = is_unsigned_serializable_v<T> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_float_type_v = is_float_serializable_v<T> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_string_type_v = is_string_serializable_v<T> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_object_type_v = is_object_serializable_v<T, O, A> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_array_type_v = is_array_serializable_v<T, O, A> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_high_precision_type_v = is_high_precision_serializable_v<T> && serializer_conversion_count_v<T, O, A> == 1;

template <typename T, bool O, bool A>
constexpr bool is_jsonc_type_v = std::convertible_to<std::remove_cvref_t<T>, jsonc::detail::basic_jsonc<O, A>>;

template <typename T, bool O, bool A>
constexpr bool is_stringifiable_type_v = is_string_type_v<T, O, A> || is_string_convertible_v<T> || std::is_enum_v<T>;

template <typename T>
constexpr bool is_least_stringifiable_type_v = is_string_serializable_v<T> || is_string_convertible_v<T> || std::is_enum_v<T>;

template <typename T, bool O, bool A>
constexpr bool is_reflectable_v = std::is_aggregate_v<T> || is_object_serializable_v<T, O, A> || is_array_serializable_v<T, O, A>
                               || is_associative_v<T> || traits::is_array_like_v<T> || traits::is_tuple_like_v<T>;

template <typename>
struct serializer_arg {};

template <typename R, typename A0>
struct serializer_arg<R (*)(A0)> {
    using arg_type = A0;
};

template <typename F>
using serializer_arg_t = typename serializer_arg<F>::arg_type;

template <typename F>
constexpr bool is_key_formatter_v = requires(F f, std::string_view sv) {
    { f(sv) } -> std::convertible_to<std::string>;
} || requires(F f, std::string_view sv) {
    { f(sv) } -> std::convertible_to<std::string_view>;
};

} // namespace jsonc::traits

} // namespace sculk::reflection