// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/detail/enum.hpp"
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
    if constexpr (renamed_traits<V>::value) return is_null_field(value.storage());
    else if constexpr (optional_traits<V>::value) return !value || is_null_field(*value);
    else if constexpr (reflection::detail::adapters::variant_traits<V>::value)
        return !value.valueless_by_exception() && std::visit([](const auto& item) { return is_null_field(item); }, value);
    else return std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>;
}

template <bool SortKeys, typename T, typename F>
std::expected<void, std::string>
write_value(simdjson::builder::string_builder& builder, const T& value, const serialization_options& opts, F& formatter) {
    using V = std::remove_cvref_t<T>;
    if constexpr (renamed_traits<V>::value) {
        return write_value<SortKeys>(builder, value.storage(), opts, formatter);
    } else if constexpr (optional_traits<V>::value) {
        if (value) return write_value<SortKeys>(builder, *value, opts, formatter);
        builder.append_null();
    } else if constexpr (reflection::detail::adapters::variant_traits<V>::value) {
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
    } else if constexpr (std::same_as<V, std::string> || std::same_as<V, std::string_view>) {
        builder.escape_and_append_with_quotes(std::string_view(value));
    } else if constexpr (std::is_enum_v<V>) {
        if (opts.enum_cast_prefer_string) {
            if (auto name = enum_detail::to_name(value)) {
                builder.escape_and_append_with_quotes(*name);
                return {};
            }
        }
        return write_value<SortKeys>(builder, std::to_underlying(value), opts, formatter);
    } else if constexpr (sequence_traits<V>::value || vector_bool_traits<V>::value) {
        builder.start_array();
        bool first = true;
        for (const auto& item : value) {
            if (!first) builder.append_comma();
            first = false;
            if constexpr (vector_bool_traits<V>::value) {
                if (auto result = write_value<SortKeys>(builder, static_cast<bool>(item), opts, formatter); !result) return result;
            } else {
                if (auto result = write_value<SortKeys>(builder, item, opts, formatter); !result) return result;
            }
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
