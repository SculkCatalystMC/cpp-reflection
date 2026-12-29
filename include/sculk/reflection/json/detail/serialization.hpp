// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/detail/enum.hpp"
#include "sculk/reflection/json/detail/deserialization.hpp"
#include "sculk/reflection/json/detail/serializer.hpp"
#include "sculk/reflection/json/options.hpp"

#include <simdjson.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sculk::reflection::json::detail {

namespace aggregate = reflection::detail::aggregate::detail;
using reflection::detail::adapters::field_name;
using reflection::detail::adapters::map_traits;
using reflection::detail::adapters::optional_traits;
using reflection::detail::adapters::renamed_traits;
using reflection::detail::adapters::sequence_traits;
using reflection::detail::adapters::tuple_traits;
using reflection::detail::adapters::unique_field_names;
using reflection::detail::adapters::vector_bool_traits;

template <typename T>
bool is_null_field(const T& value) {
    using V = std::remove_cvref_t<T>;
    if constexpr (std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>) return true;
    else if constexpr (
        custom_count<V> == 0 && (renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value || ranged_traits<V>::value)
    )
        return is_null_field(value.storage());
    else if constexpr (custom_count<V> == 0 && optional_traits<V>::value) return !value || is_null_field(*value);
    else if constexpr (custom_count<V> == 0 && reflection::detail::adapters::variant_traits<V>::value)
        return !value.valueless_by_exception() && std::visit([](const auto& item) { return is_null_field(item); }, value);
    else return false;
}

template <bool SortKeys, typename T, typename F>
std::expected<void, std::string>
write_value(simdjson::builder::string_builder& builder, const T& value, const serialization_options& opts, F& formatter) {
    using V = std::remove_cvref_t<T>;
    static_assert(
        std::is_arithmetic_v<V> || std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate> || custom_count<V> <= 1,
        "JSON serializer must define at most one conversion pair"
    );
    if constexpr (
        (renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value) && custom_count<V> == 0
    ) {
        return write_value<SortKeys>(builder, value.storage(), opts, formatter);
    } else if constexpr (optional_traits<V>::value && custom_count<V> == 0) {
        if (value) return write_value<SortKeys>(builder, *value, opts, formatter);
        builder.append_null();
    } else if constexpr (reflection::detail::adapters::variant_traits<V>::value && custom_count<V> == 0) {
        if (value.valueless_by_exception()) return std::unexpected("variant has no value");
        return std::visit([&](const auto& item) { return write_value<SortKeys>(builder, item, opts, formatter); }, value);
    } else if constexpr (std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>) {
        builder.append_null();
    } else if constexpr (std::same_as<V, bool>) {
        builder.append_raw(value ? "true" : "false");
    } else if constexpr (std::is_integral_v<V>) {
        if constexpr (std::is_signed_v<V>) builder.append(static_cast<std::int64_t>(value));
        else builder.append(static_cast<std::uint64_t>(value));
    } else if constexpr (std::is_floating_point_v<V>) {
        if (!std::isfinite(value)) return std::unexpected("non-finite numbers cannot be serialized");
        builder.append(static_cast<double>(value));
    } else if constexpr ((std::same_as<V, std::string> || std::same_as<V, std::string_view>) && custom_count<V> == 0) {
        builder.escape_and_append_with_quotes(std::string_view(value));
    } else if constexpr (custom_boolean<V>) {
        return write_value<SortKeys>(builder, static_cast<bool>(serializer<V>::to_boolean(value)), opts, formatter);
    } else if constexpr (custom_signed<V>) {
        return write_value<SortKeys>(builder, static_cast<std::int64_t>(serializer<V>::to_signed(value)), opts, formatter);
    } else if constexpr (custom_unsigned<V>) {
        return write_value<SortKeys>(builder, static_cast<std::uint64_t>(serializer<V>::to_unsigned(value)), opts, formatter);
    } else if constexpr (custom_float<V>) {
        return write_value<SortKeys>(builder, static_cast<long double>(serializer<V>::to_float(value)), opts, formatter);
    } else if constexpr (custom_string<V>) {
        return write_value<SortKeys>(builder, static_cast<std::string>(serializer<V>::to_string(value)), opts, formatter);
    } else if constexpr (custom_number<V>) {
        std::string number = serializer<V>::to_any_number(value);
        if (!valid_number_token(number) || number.empty() || number.back() == ' ' || number.back() == '\t' || number.back() == '\r'
            || number.back() == '\n')
            return std::unexpected("invalid number from custom serializer");
        builder.append_raw(number);
    } else if constexpr (custom_array<V>) {
        return write_value<SortKeys>(builder, serializer<V>::to_array(value), opts, formatter);
    } else if constexpr (custom_object<V>) {
        return write_value<SortKeys>(builder, serializer<V>::to_object(value), opts, formatter);
    } else if constexpr (std::is_enum_v<V>) {
        if (opts.enum_cast_prefer_string) {
            if (auto name = enum_detail::to_name(value)) {
                builder.escape_and_append_with_quotes(*name);
                return {};
            }
        }
        return write_value<SortKeys>(builder, std::to_underlying(value), opts, formatter);
    } else if constexpr (
        sequence_traits<V>::value || vector_bool_traits<V>::value || reflection::detail::adapters::valarray_traits<V>::value || mutable_sequence<V>
    ) {
        builder.start_array();
        bool first  = true;
        auto append = [&](const auto& item) -> std::expected<void, std::string> {
            if (!first) builder.append_comma();
            first = false;
            if constexpr (vector_bool_traits<V>::value) return write_value<SortKeys>(builder, static_cast<bool>(item), opts, formatter);
            else return write_value<SortKeys>(builder, item, opts, formatter);
        };
        if constexpr (reflection::detail::adapters::valarray_traits<V>::value) {
            for (std::size_t i = 0; i < value.size(); ++i) {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- i is bounded by size().
                if (auto result = append(value[i]); !result) return result;
            }
        } else {
            for (const auto& item : value)
                if (auto result = append(item); !result) return result;
        }
        builder.end_array();
    } else if constexpr (tuple_traits<V>::value) {
        builder.start_array();
        std::expected<void, std::string> status;
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (
                [&] {
                    if (!status) return;
                    if constexpr (I != 0) builder.append_comma();
                    status = write_value<SortKeys>(builder, std::get<I>(value), opts, formatter);
                }(),
                ...);
        }(std::make_index_sequence<std::tuple_size_v<V>>{});
        if (!status) return status;
        builder.end_array();
    } else if constexpr (map_traits<V>::value) {
        builder.start_object();
        bool first       = true;
        auto write_entry = [&](const auto& entry) -> std::expected<void, std::string> {
            if (!opts.keep_null && is_null_field(entry.second)) return {};
            if (!first) builder.append_comma();
            first = false;
            builder.escape_and_append_with_quotes(entry.first);
            builder.append_colon();
            return write_value<SortKeys>(builder, entry.second, opts, formatter);
        };
        if constexpr (SortKeys) {
            std::vector<const typename V::value_type*> entries;
            entries.reserve(value.size());
            for (const auto& entry : value) entries.push_back(std::addressof(entry));
            std::ranges::sort(entries, {}, [](const auto* entry) { return std::string_view(entry->first); });
            for (const auto* entry : entries) {
                if (auto result = write_entry(*entry); !result) return result;
            }
        } else {
            for (const auto& entry : value) {
                if (auto result = write_entry(entry); !result) return result;
            }
        }
        builder.end_object();
    } else if constexpr (associative<V>) {
        using entry_type = typename V::value_type;
        if constexpr (SortKeys) {
            std::vector<std::pair<std::string, const entry_type*>> entries{};
            std::unordered_set<std::string>                        names{};
            for (const auto& entry : value) {
                if (!opts.keep_null && is_null_field(entry.second)) continue;
                auto name = key_to_string(entry.first);
                if (!name) return std::unexpected(std::move(name.error()));
                if (!names.emplace(*name).second) return std::unexpected("duplicate serialized map key: " + *name);
                entries.emplace_back(std::move(*name), std::addressof(entry));
            }
            std::ranges::sort(entries, {}, [](const auto& entry) -> const std::string& { return entry.first; });
            builder.start_object();
            bool first = true;
            for (const auto& [name, entry] : entries) {
                if (!first) builder.append_comma();
                first = false;
                builder.escape_and_append_with_quotes(name);
                builder.append_colon();
                if (auto status = write_value<SortKeys>(builder, entry->second, opts, formatter); !status) return status;
            }
        } else {
            std::unordered_set<std::string> names{};
            builder.start_object();
            bool first = true;
            for (const auto& entry : value) {
                if (!opts.keep_null && is_null_field(entry.second)) continue;
                auto name = key_to_string(entry.first);
                if (!name) return std::unexpected(std::move(name.error()));
                if (!names.emplace(*name).second) return std::unexpected("duplicate serialized map key: " + *name);
                if (!first) builder.append_comma();
                first = false;
                builder.escape_and_append_with_quotes(*name);
                builder.append_colon();
                if (auto status = write_value<SortKeys>(builder, entry.second, opts, formatter); !status) return status;
            }
        }
        builder.end_object();
    } else if constexpr (string_convertible<V>) {
        return write_value<SortKeys>(builder, std::string(value), opts, formatter);
    } else if constexpr (std::is_aggregate_v<V> && std::is_class_v<V>) {
        constexpr auto count = aggregate::count<V>();
        static_assert(unique_field_names<V>(std::make_index_sequence<count>{}), "JSON reflection fields must have distinct names");
        auto names = reflection::detail::adapters::formatted_field_names<V>(formatter, std::make_index_sequence<count>{});
        if (!names) return std::unexpected(names.error());
        std::array<std::size_t, count> order{};
        // The indices in order are generated within the bounds shared by names.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        for (std::size_t i = 0; i < count; ++i) order[i] = i;
        if constexpr (SortKeys) std::ranges::sort(order, {}, [&](std::size_t i) -> const std::string& { return (*names)[i]; });
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        auto fields = aggregate::fields(value);
        builder.start_object();
        std::expected<void, std::string> status;
        bool                             first = true;
        for (auto index : order) {
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                ((index == I ? static_cast<void>([&] {
                     if (!status) return;
                     const auto& field = *aggregate::pointer_at<I>(fields);
                     if (!opts.keep_null && is_null_field(field)) return;
                     if (!first) builder.append_comma();
                     first = false;
                     builder.escape_and_append_with_quotes(std::get<I>(*names));
                     builder.append_colon();
                     status = write_value<SortKeys>(builder, field, opts, formatter);
                 }())
                             : void()),
                 ...);
            }(std::make_index_sequence<count>{});
        }
        if (!status) return status;
        builder.end_object();
    } else {
        static_assert(!sizeof(V), "This type is not supported by JSON reflection");
    }
    return {};
}

} // namespace sculk::reflection::json::detail
