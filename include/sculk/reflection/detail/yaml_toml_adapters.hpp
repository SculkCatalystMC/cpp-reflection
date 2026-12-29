// Copyright © 2026 SculkCatalystMC. All rights reserved.
// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/utils/string_utils.hpp"
#include <charconv>
#include <cmath>
#include <cstdint>
#include <limits>
#include <ranges>

namespace sculk::reflection::detail::yaml_toml_adapters {

template <typename T>
concept string_convertible = !std::same_as<T, std::string> && !std::same_as<T, std::string_view> && std::is_constructible_v<std::string, const T&>
                          && std::is_assignable_v<T&, std::string>;

template <typename T>
concept associative = std::ranges::range<T> && requires(T& value, typename T::key_type key, typename T::mapped_type mapped) {
    value.clear();
    { value.emplace(std::move(key), std::move(mapped)).second } -> std::convertible_to<bool>;
};

template <typename T>
concept sequence =
    std::ranges::range<T> && !associative<T> && !std::same_as<T, std::string> && !adapters::sequence_traits<T>::value
    && !adapters::vector_bool_traits<T>::value && !adapters::tuple_traits<T>::value && requires(T& value, typename T::value_type element) {
           value.clear();
           requires requires { value.emplace_back(std::move(element)); } || requires { value.insert(std::move(element)); }
                        || requires { value.insert_after(value.before_begin(), std::move(element)); };
       };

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
void append(T& value, Cursor& cursor, typename T::value_type element) {
    if constexpr (requires { value.insert_after(cursor, std::move(element)); }) {
        cursor = value.insert_after(cursor, std::move(element));
    } else if constexpr (requires { value.emplace_back(std::move(element)); }) {
        value.emplace_back(std::move(element));
    } else value.insert(std::move(element));
}

enum class conversion_kind { none, boolean, signed_integer, unsigned_integer, floating, string, object, array, any_number, value };

template <template <typename> class S, typename T>
concept custom_object_conversion = requires(const T& value) {
    S<T>::to_object(value);
    requires requires(const std::remove_cvref_t<decltype(S<T>::to_object(value))>& input) {
        { S<T>::from_object(input) } -> std::convertible_to<std::optional<T>>;
    };
};

template <template <typename> class S, typename T>
concept custom_array_conversion = requires(const T& value) {
    S<T>::to_array(value);
    requires requires(const std::remove_cvref_t<decltype(S<T>::to_array(value))>& input) {
        { S<T>::from_array(input) } -> std::convertible_to<std::optional<T>>;
    };
};

template <template <typename> class S, typename T>
concept custom_value_conversion = requires(const T& value) {
    S<T>::to_value(value);
    requires requires(const std::remove_cvref_t<decltype(S<T>::to_value(value))>& input) {
        { S<T>::from_value(input) } -> std::convertible_to<std::optional<T>>;
    };
};

template <template <typename> class S, typename T>
consteval int conversion_count() {
    constexpr bool boolean = requires(const T& v, bool x) {
        { S<T>::to_boolean(v) } -> std::convertible_to<bool>;
        { S<T>::from_boolean(x) } -> std::convertible_to<std::optional<T>>;
    };
    constexpr bool signed_integer = requires(const T& v, std::int64_t x) {
        { S<T>::to_signed(v) } -> std::convertible_to<std::int64_t>;
        { S<T>::from_signed(x) } -> std::convertible_to<std::optional<T>>;
    };
    constexpr bool unsigned_integer = requires(const T& v, std::uint64_t x) {
        { S<T>::to_unsigned(v) } -> std::convertible_to<std::uint64_t>;
        { S<T>::from_unsigned(x) } -> std::convertible_to<std::optional<T>>;
    };
    constexpr bool floating = requires(const T& v, long double x) {
        { S<T>::to_float(v) } -> std::convertible_to<long double>;
        { S<T>::from_float(x) } -> std::convertible_to<std::optional<T>>;
    };
    constexpr bool string = requires(const T& v, std::string_view x) {
        { S<T>::to_string(v) } -> std::convertible_to<std::string>;
        { S<T>::from_string(x) } -> std::convertible_to<std::optional<T>>;
    };
    constexpr bool object     = custom_object_conversion<S, T>;
    constexpr bool array      = custom_array_conversion<S, T>;
    constexpr bool any_number = requires(const T& v, std::string_view x) {
        { S<T>::to_any_number(v) } -> std::convertible_to<std::string>;
        { S<T>::from_any_number(x) } -> std::convertible_to<std::optional<T>>;
    };
    constexpr bool value = custom_value_conversion<S, T>;
    return int(boolean) + int(signed_integer) + int(unsigned_integer) + int(floating) + int(string) + int(object) + int(array) + int(any_number)
         + int(value);
}

template <template <typename> class S, typename T>
consteval auto representation() {
    static_assert(conversion_count<S, T>() <= 1, "serializer must define at most one bidirectional conversion category");
    if constexpr (requires(const T& v, bool x) {
                      { S<T>::to_boolean(v) } -> std::convertible_to<bool>;
                      { S<T>::from_boolean(x) } -> std::convertible_to<std::optional<T>>;
                  })
        return std::pair{conversion_kind::boolean, std::type_identity<bool>{}};
    else if constexpr (requires(const T& v, std::int64_t x) {
                           { S<T>::to_signed(v) } -> std::convertible_to<std::int64_t>;
                           { S<T>::from_signed(x) } -> std::convertible_to<std::optional<T>>;
                       })
        return std::pair{conversion_kind::signed_integer, std::type_identity<std::int64_t>{}};
    else if constexpr (requires(const T& v, std::uint64_t x) {
                           { S<T>::to_unsigned(v) } -> std::convertible_to<std::uint64_t>;
                           { S<T>::from_unsigned(x) } -> std::convertible_to<std::optional<T>>;
                       })
        return std::pair{conversion_kind::unsigned_integer, std::type_identity<std::uint64_t>{}};
    else if constexpr (requires(const T& v, long double x) {
                           { S<T>::to_float(v) } -> std::convertible_to<long double>;
                           { S<T>::from_float(x) } -> std::convertible_to<std::optional<T>>;
                       })
        return std::pair{conversion_kind::floating, std::type_identity<long double>{}};
    else if constexpr (requires(const T& v, std::string_view x) {
                           { S<T>::to_string(v) } -> std::convertible_to<std::string>;
                           { S<T>::from_string(x) } -> std::convertible_to<std::optional<T>>;
                       })
        return std::pair{conversion_kind::string, std::type_identity<std::string>{}};
    else if constexpr (custom_object_conversion<S, T>)
        return std::pair{conversion_kind::object, std::type_identity<std::remove_cvref_t<decltype(S<T>::to_object(std::declval<const T&>()))>>{}};
    else if constexpr (custom_array_conversion<S, T>)
        return std::pair{conversion_kind::array, std::type_identity<std::remove_cvref_t<decltype(S<T>::to_array(std::declval<const T&>()))>>{}};
    else if constexpr (requires(const T& v, std::string_view x) {
                           { S<T>::to_any_number(v) } -> std::convertible_to<std::string>;
                           { S<T>::from_any_number(x) } -> std::convertible_to<std::optional<T>>;
                       })
        return std::pair{conversion_kind::any_number, std::type_identity<std::string>{}};
    else if constexpr (custom_value_conversion<S, T>)
        return std::pair{conversion_kind::value, std::type_identity<std::remove_cvref_t<decltype(S<T>::to_value(std::declval<const T&>()))>>{}};
    else return std::pair{conversion_kind::none, std::type_identity<void>{}};
}

template <template <typename> class S, typename T>
using representation_t = typename decltype(representation<S, T>().second)::type;

template <template <typename> class S, typename T>
auto to_representation(const T& value) {
    constexpr auto kind = representation<S, T>().first;
    using R             = representation_t<S, T>;
    if constexpr (kind == conversion_kind::boolean) return static_cast<R>(S<T>::to_boolean(value));
    else if constexpr (kind == conversion_kind::signed_integer) return static_cast<R>(S<T>::to_signed(value));
    else if constexpr (kind == conversion_kind::unsigned_integer) return static_cast<R>(S<T>::to_unsigned(value));
    else if constexpr (kind == conversion_kind::floating) return static_cast<R>(S<T>::to_float(value));
    else if constexpr (kind == conversion_kind::string) return std::string(S<T>::to_string(value));
    else if constexpr (kind == conversion_kind::object) return S<T>::to_object(value);
    else if constexpr (kind == conversion_kind::array) return S<T>::to_array(value);
    else if constexpr (kind == conversion_kind::any_number) return std::string(S<T>::to_any_number(value));
    else return S<T>::to_value(value);
}

template <typename>
struct serializer_argument;
template <typename R, typename A>
struct serializer_argument<R (*)(A)> {
    using type = std::remove_cvref_t<A>;
};
template <typename R, typename A>
struct serializer_argument<R (*)(A) noexcept> : serializer_argument<R (*)(A)> {};

template <typename N, typename R>
std::optional<N> checked_number(R value) {
    static_assert(std::is_arithmetic_v<N> && !std::same_as<N, bool>, "numeric serializer parameter must be an arithmetic type");
    if constexpr (std::is_integral_v<N> && std::is_integral_v<R>) {
        if constexpr (std::is_signed_v<R> && !std::is_signed_v<N>) {
            if (value < 0) return std::nullopt;
            using U = std::make_unsigned_t<R>;
            if constexpr (std::numeric_limits<N>::digits < std::numeric_limits<U>::digits)
                if (static_cast<U>(value) > static_cast<U>(std::numeric_limits<N>::max())) return std::nullopt;
        } else if constexpr (!std::is_signed_v<R> && std::is_signed_v<N>) {
            if constexpr (std::numeric_limits<N>::digits < std::numeric_limits<R>::digits)
                if (value > static_cast<R>(std::numeric_limits<N>::max())) return std::nullopt;
        } else if constexpr (std::numeric_limits<N>::digits < std::numeric_limits<R>::digits) {
            if (value < static_cast<R>(std::numeric_limits<N>::lowest()) || value > static_cast<R>(std::numeric_limits<N>::max()))
                return std::nullopt;
        }
    } else if constexpr (std::is_floating_point_v<R> && std::is_integral_v<N>) {
        const auto limit = std::ldexp(R{1}, std::numeric_limits<N>::digits);
        if (!std::isfinite(value) || std::trunc(value) != value || value >= limit || (std::is_signed_v<N> ? value < -limit : value < R{0}))
            return std::nullopt;
    } else if constexpr (std::is_floating_point_v<N>) {
        if (std::isfinite(value)
            && (static_cast<long double>(value) > static_cast<long double>(std::numeric_limits<N>::max())
                || static_cast<long double>(value) < static_cast<long double>(std::numeric_limits<N>::lowest())))
            return std::nullopt;
        if (!std::isfinite(value)
            && ((std::isnan(value) && !std::numeric_limits<N>::has_quiet_NaN) || (std::isinf(value) && !std::numeric_limits<N>::has_infinity)))
            return std::nullopt;
        const auto converted = static_cast<N>(value);
        if (value != R{0} && converted == N{0}) return std::nullopt;
        return converted;
    }
    return static_cast<N>(value);
}

template <template <typename> class S, typename T>
std::optional<T> from_representation(const representation_t<S, T>& value) {
    constexpr auto kind = representation<S, T>().first;
    if constexpr (kind == conversion_kind::boolean) return S<T>::from_boolean(value);
    else if constexpr (kind == conversion_kind::signed_integer) {
        using N        = typename serializer_argument<decltype(&S<T>::from_signed)>::type;
        auto converted = checked_number<N>(value);
        if (!converted) return std::nullopt;
        return S<T>::from_signed(*converted);
    } else if constexpr (kind == conversion_kind::unsigned_integer) {
        using N        = typename serializer_argument<decltype(&S<T>::from_unsigned)>::type;
        auto converted = checked_number<N>(value);
        if (!converted) return std::nullopt;
        return S<T>::from_unsigned(*converted);
    } else if constexpr (kind == conversion_kind::floating) {
        using N        = typename serializer_argument<decltype(&S<T>::from_float)>::type;
        auto converted = checked_number<N>(value);
        if (!converted) return std::nullopt;
        return S<T>::from_float(*converted);
    } else if constexpr (kind == conversion_kind::string) return S<T>::from_string(value);
    else if constexpr (kind == conversion_kind::object) return S<T>::from_object(value);
    else if constexpr (kind == conversion_kind::array) return S<T>::from_array(value);
    else if constexpr (kind == conversion_kind::any_number) return S<T>::from_any_number(value);
    else return S<T>::from_value(value);
}

inline bool valid_number(std::string_view text) {
    std::size_t i{};
    const auto  digit = [](char c) { return c >= '0' && c <= '9'; };
    // Every access is guarded by i < text.size(), including after advancing i.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (i < text.size() && text[i] == '-') ++i;
    if (i == text.size()) return false;
    if (text[i] == '0') ++i;
    else {
        if (text[i] < '1' || text[i] > '9') return false;
        do { ++i; } while (i < text.size() && digit(text[i]));
    }
    if (i < text.size() && text[i] == '.') {
        ++i;
        const auto start = i;
        while (i < text.size() && digit(text[i])) ++i;
        if (i == start) return false;
    }
    if (i < text.size() && (text[i] == 'e' || text[i] == 'E')) {
        ++i;
        if (i < text.size() && (text[i] == '+' || text[i] == '-')) ++i;
        const auto start = i;
        while (i < text.size() && digit(text[i])) ++i;
        if (i == start) return false;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return i == text.size();
}

template <template <typename> class S, typename T>
concept custom_key = requires(const T& value, std::string_view text) {
    { S<T>::to_string(value) } -> std::convertible_to<std::string>;
    { S<T>::from_string(text) } -> std::convertible_to<std::optional<T>>;
};

template <template <typename> class S, typename T>
std::expected<std::string, std::string> key_to_string(const T& value) {
    static_assert(conversion_count<S, T>() <= 1, "serializer must define at most one bidirectional conversion category");
    if constexpr (custom_key<S, T>) return std::string(S<T>::to_string(value));
    else if constexpr (std::same_as<T, std::string>) return value;
    else if constexpr (std::is_enum_v<T>) {
        if (auto name = string_utils::enum_to_str<T, true>(value)) return *name;
        return std::to_string(std::to_underlying(value));
    } else if constexpr (std::is_arithmetic_v<T>) {
        if constexpr (std::same_as<T, bool>) return value ? "true" : "false";
        else {
            char buffer[128];
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
            auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), value);
            if (error != std::errc{}) return std::unexpected("cannot format key");
            return std::string(buffer, end);
        }
    } else if constexpr (std::is_constructible_v<std::string, const T&>) return std::string(value);
    else return std::unexpected("unsupported key type");
}

template <template <typename> class S, typename T>
std::optional<T> key_from_string(std::string_view text, bool case_sensitive) {
    static_assert(conversion_count<S, T>() <= 1, "serializer must define at most one bidirectional conversion category");
    if constexpr (custom_key<S, T>) return S<T>::from_string(text);
    else if constexpr (std::same_as<T, std::string>) return std::string(text);
    else if constexpr (std::is_enum_v<T>) return string_utils::str_to_enum<T, true>(text, case_sensitive);
    else if constexpr (std::same_as<T, bool>) {
        if (text == "true") return true;
        if (text == "false") return false;
        return std::nullopt;
    } else if constexpr (std::is_arithmetic_v<T>) {
        T value{};
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (error == std::errc{} && end == text.data() + text.size()) return value;
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        return std::nullopt;
    } else if constexpr (std::is_constructible_v<T, std::string>) return T(std::string(text));
    else if constexpr (std::is_default_constructible_v<T> && std::is_assignable_v<T&, std::string>) {
        T value{};
        value = std::string(text);
        return value;
    } else return std::nullopt;
}

} // namespace sculk::reflection::detail::yaml_toml_adapters
