// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/detail/aggregate.hpp"
#include "sculk/reflection/renamed.hpp"

#include <array>
#include <concepts>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

namespace sculk::reflection::detail::adapters {

namespace aggregate = ::sculk::reflection::detail::aggregate::detail;

template <typename T>
struct variant_traits {
    static constexpr bool value         = false;
    static constexpr bool has_monostate = false;
};
template <typename... T>
struct variant_traits<std::variant<T...>> {
    static constexpr bool value         = true;
    static constexpr bool has_monostate = (std::same_as<T, std::monostate> || ...);
};

template <std::size_t I = 0, typename... T>
void set_monostate(std::variant<T...>& value) {
    if constexpr (I < sizeof...(T)) {
        if constexpr (std::same_as<std::variant_alternative_t<I, std::variant<T...>>, std::monostate>) value.template emplace<I>();
        else set_monostate<I + 1>(value);
    }
}

inline void append_error(std::expected<void, std::string>& status, std::string error) {
    if (status) status = std::unexpected(std::move(error));
    else status.error().append("\n").append(error);
}

template <typename F>
concept key_formatter = requires(F& formatter, std::string_view name) {
    { std::invoke(formatter, name) } -> std::convertible_to<std::string>;
} || requires(F& formatter, std::string_view name) {
    { std::invoke(formatter, name) } -> std::convertible_to<std::string_view>;
};

template <typename F>
concept simple_error_handler = requires(F& handler, std::string_view text) {
    { std::invoke(handler, text) } -> std::same_as<void>;
};

template <typename F>
concept detailed_error_handler = requires(F& handler, std::string_view diagnostic, std::optional<std::string_view> input) {
    { std::invoke(handler, diagnostic, input) } -> std::same_as<void>;
};

template <typename F>
concept error_handler = simple_error_handler<F> || detailed_error_handler<F>;

template <typename F>
concept optional_error_handler = error_handler<F> || std::is_null_pointer_v<std::remove_cvref_t<F>>;

template <typename F>
void notify_load_error(F& handler, std::string_view diagnostic, std::optional<std::string_view> input = std::nullopt) {
    if constexpr (detailed_error_handler<F>) std::invoke(handler, diagnostic, input);
    else if constexpr (simple_error_handler<F>)
        if (input && !input->empty()) std::invoke(handler, *input);
}

template <typename F>
void notify_save_error(F& handler, std::string_view diagnostic) {
    if constexpr (detailed_error_handler<F>) std::invoke(handler, diagnostic, std::nullopt);
    else if constexpr (simple_error_handler<F>) std::invoke(handler, diagnostic);
}

template <typename T>
struct renamed_traits {
    static constexpr bool value = false;
};
template <typename T, fixed_string Name>
struct renamed_traits<renamed<T, Name>> {
    static constexpr bool value = true;
};

template <typename T>
struct sequence_traits {
    static constexpr bool value = false;
};
template <typename T, typename A>
struct sequence_traits<std::vector<T, A>> {
    static constexpr bool value   = !std::same_as<T, bool>;
    static constexpr bool dynamic = true;
};
template <typename T, std::size_t N>
struct sequence_traits<std::array<T, N>> {
    static constexpr bool value   = true;
    static constexpr bool dynamic = false;
};

template <typename T>
struct optional_traits {
    static constexpr bool value = false;
};
template <typename T>
struct optional_traits<std::optional<T>> {
    static constexpr bool value = true;
};

template <typename T>
struct map_traits {
    static constexpr bool value = false;
};
template <typename V, typename C, typename A>
struct map_traits<std::map<std::string, V, C, A>> {
    static constexpr bool value = true;
};
template <typename V, typename H, typename E, typename A>
struct map_traits<std::unordered_map<std::string, V, H, E, A>> {
    static constexpr bool value = true;
};

template <typename T>
struct tuple_traits {
    static constexpr bool value = false;
};
template <typename... T>
struct tuple_traits<std::tuple<T...>> {
    static constexpr bool value = true;
};
template <typename A, typename B>
struct tuple_traits<std::pair<A, B>> {
    static constexpr bool value = true;
};
template <typename T>
struct vector_bool_traits {
    static constexpr bool value = false;
};
template <typename A>
struct vector_bool_traits<std::vector<bool, A>> {
    static constexpr bool value = true;
};

template <typename T, std::size_t I>
using field_type = std::remove_cvref_t<decltype(*aggregate::pointer_at<I>(aggregate::fields(std::declval<T&>())))>;

template <typename T, std::size_t I>
consteval std::string_view field_name() {
    using V = field_type<T, I>;
    if constexpr (renamed_traits<V>::value) return V::view();
    else return aggregate::name<T, I>();
}

template <typename T, std::size_t... I>
consteval bool unique_field_names(std::index_sequence<I...>) {
    constexpr std::array<std::string_view, sizeof...(I)> names{field_name<T, I>()...};
    for (auto current = names.begin(); current != names.end(); ++current)
        for (auto previous = names.begin(); previous != current; ++previous)
            if (*current == *previous) return false;
    return true;
}

template <typename T, key_formatter F, std::size_t... I>
std::expected<std::array<std::string, sizeof...(I)>, std::string> formatted_field_names(F& formatter, std::index_sequence<I...>) {
    [[maybe_unused]] auto make_name = [&]<std::size_t Index>() -> std::string {
        if constexpr (renamed_traits<field_type<T, Index>>::value) return std::string(field_name<T, Index>());
        else return std::string(std::invoke(formatter, aggregate::name<T, Index>()));
    };
    std::array<std::string, sizeof...(I)> names{make_name.template operator()<I>()...};
    std::unordered_set<std::string_view>  unique{};
    for (const auto& name : names)
        if (!unique.emplace(name).second) return std::unexpected("duplicate formatted field: " + name);
    return names;
}

} // namespace sculk::reflection::detail::adapters
