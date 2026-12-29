// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/toml/detail/common.hpp"

namespace sculk::reflection::toml::detail {

template <typename T>
std::expected<node, std::string> custom_comments(const T& value, std::expected<node, std::string> result, const serialization_options& opts) {
    if constexpr (annotated_traits<T>::value) {
        if (result && !opts.ignore_comments && !result->is_empty()) {
            for (const auto& comment : value.get_comments()) {
                if (!valid_utf8(comment) || comment.find_first_of("\r\n") != std::string::npos) return std::unexpected("invalid TOML comment");
                result->comments().push_back("# " + comment);
            }
        }
    }
    return result;
}

template <typename T, typename F>
std::expected<node, std::string> write(const T& value, const serialization_options& opts, F& formatter) {
    using V = std::remove_cvref_t<T>;
    if constexpr (
        (traits::renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value) && !has_custom<V>
    ) {
        auto result = write(value.storage(), opts, formatter);
        if constexpr (annotated_traits<V>::value) {
            if (result && !opts.ignore_comments && !result->is_empty()) {
                for (const auto& comment : value.get_comments()) {
                    if (!valid_utf8(comment) || comment.find_first_of("\r\n") != std::string::npos) return std::unexpected("invalid TOML comment");
                    result->comments().push_back("# " + comment);
                }
            }
        }
        return result;
    } else if constexpr (has_custom<V> && extended::representation<serializer, V>().first == extended::conversion_kind::any_number) {
        auto text = extended::to_representation<serializer>(value);
        if (!extended::valid_number(text)) return std::unexpected("invalid number from custom TOML serializer");
        if (text.find_first_of(".eE") == std::string::npos) {
            std::int64_t number{};
            // The offset is the length of the string.
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
            auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
            if (error != std::errc{} || end != text.data() + text.size()) return std::unexpected("integer is outside TOML's 64-bit range");
            // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
            return custom_comments(value, write(number, opts, formatter), opts);
        }
        double number{};
        // The offset is the length of the string.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
        if (error != std::errc{} || end != text.data() + text.size() || !std::isfinite(number))
            return std::unexpected("number is outside TOML's floating-point range");
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        return custom_comments(value, write(number, opts, formatter), opts);
    } else if constexpr (has_custom<V>) {
        return custom_comments(value, write(extended::to_representation<serializer>(value), opts, formatter), opts);
    } else if constexpr (traits::optional_traits<V>::value) {
        if (!value) return node{};
        return write(*value, opts, formatter);
    } else if constexpr (traits::variant_traits<V>::value) {
        if (value.valueless_by_exception()) return std::unexpected("variant has no value");
        return std::visit([&](const auto& item) { return write(item, opts, formatter); }, value);
    } else if constexpr (std::same_as<V, std::monostate> || std::same_as<V, std::nullptr_t>) {
        return node{};
    } else if constexpr (extended::string_convertible<V>) {
        return write(std::string(value), opts, formatter);
    } else if constexpr (std::same_as<V, bool> || std::same_as<V, std::string>) {
        if constexpr (std::same_as<V, std::string>)
            if (!valid_utf8(value)) return std::unexpected("TOML string contains invalid UTF-8");
        return node(value);
    } else if constexpr (std::is_integral_v<V>) {
        if (!fits_toml_integer(value)) return std::unexpected("integer is outside TOML's 64-bit range");
        return node(static_cast<std::int64_t>(value));
    } else if constexpr (std::is_floating_point_v<V>) {
        if (std::isfinite(value) && (value > std::numeric_limits<double>::max() || value < std::numeric_limits<double>::lowest()))
            return std::unexpected("floating-point value is outside TOML's range");
        if (std::isfinite(value) && static_cast<V>(static_cast<double>(value)) != value)
            return std::unexpected("floating-point value cannot be represented as TOML double");
        node result(static_cast<double>(value));
        result.as_floating_fmt(std::nothrow).prec = std::numeric_limits<double>::max_digits10;
        return result;
    } else if constexpr (std::is_enum_v<V>) {
        if (opts.enum_cast_prefer_string) {
            if (auto name = enum_detail::to_name(value)) return node(*name);
        }
        if constexpr (std::same_as<std::underlying_type_t<V>, bool>) return write(static_cast<int>(std::to_underlying(value)), opts, formatter);
        else return write(std::to_underlying(value), opts, formatter);
    } else if constexpr (
        std::same_as<V, ::toml::local_date> || std::same_as<V, ::toml::local_time> || std::same_as<V, ::toml::local_datetime>
        || std::same_as<V, ::toml::offset_datetime>
    ) {
        node result(value);
        if constexpr (std::same_as<V, ::toml::local_time>) result.as_local_time_fmt(std::nothrow).subsecond_precision = 9;
        else if constexpr (std::same_as<V, ::toml::local_datetime>) result.as_local_datetime_fmt(std::nothrow).subsecond_precision = 9;
        else if constexpr (std::same_as<V, ::toml::offset_datetime>) result.as_offset_datetime_fmt(std::nothrow).subsecond_precision = 9;
        return result;
    } else if constexpr (
        traits::sequence_traits<V>::value || traits::vector_bool_traits<V>::value || traits::tuple_traits<V>::value
        || traits::valarray_traits<V>::value || extended::sequence<V>
    ) {
        node::array_type                 items;
        std::expected<void, std::string> status;
        auto                             append = [&](const auto& item) {
            if (!status) return;
            auto child = write(item, opts, formatter);
            if (!child) status = std::unexpected(child.error());
            else if (child->is_empty()) status = std::unexpected("TOML arrays cannot contain null values");
            else items.push_back(std::move(*child));
        };
        if constexpr (traits::tuple_traits<V>::value) std::apply([&](const auto&... items_) { (append(items_), ...); }, value);
        else if constexpr (traits::valarray_traits<V>::value) {
            for (std::size_t i = 0; i < value.size(); ++i) {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- i is bounded by size().
                append(value[i]);
            }
        } else
            for (const auto& item : value) {
                if constexpr (traits::vector_bool_traits<V>::value) append(static_cast<bool>(item));
                else append(item);
            }
        if (!status) return std::unexpected(status.error());
        return node(std::move(items));
    } else if constexpr (extended::associative<V> || (std::is_aggregate_v<V> && std::is_class_v<V>)) {
        node::table_type                 table;
        std::expected<void, std::string> status;
        auto                             append = [&](const std::string& key, const auto& item) {
            if (!status) return;
            if (!valid_utf8(key)) {
                status = std::unexpected("TOML key contains invalid UTF-8");
                return;
            }
            auto child = write(item, opts, formatter);
            if (!child) status = std::unexpected("field '" + key + "': " + child.error());
            else if (!child->is_empty()) table.emplace(key, std::move(*child));
        };
        if constexpr (traits::map_traits<V>::value) {
            for (const auto& [key, item] : value) append(key, item);
        } else if constexpr (extended::associative<V>) {
            std::unordered_set<std::string> names{};
            for (const auto& [key, item] : value) {
                auto name = extended::key_to_string<serializer>(key);
                if (!name) return std::unexpected(name.error());
                if (!names.emplace(*name).second) return std::unexpected("duplicate TOML stringified key");
                append(*name, item);
            }
        } else {
            constexpr auto count = aggregate::count<V>();
            static_assert(traits::unique_field_names<V>(std::make_index_sequence<count>{}), "TOML fields must have distinct names");
            auto names = traits::formatted_field_names<V>(formatter, std::make_index_sequence<count>{});
            if (!names) return std::unexpected(names.error());
            auto fields = aggregate::fields(value);
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (append(std::get<I>(*names), *aggregate::pointer_at<I>(fields)), ...);
            }(std::make_index_sequence<count>{});
        }
        if (!status) return std::unexpected(status.error());
        return node(std::move(table));
    } else static_assert(!sizeof(V), "This type is not supported by TOML reflection");
}

inline void prepare_arrays(node& value) {
    if (value.is_table()) {
        for (auto& [key, child] : value.as_table(std::nothrow)) {
            (void)key;
            prepare_arrays(child);
        }
    } else if (value.is_array()) {
        auto& items = value.as_array(std::nothrow);
        for (auto& child : items) prepare_arrays(child);
        if (!value.comments().empty() && !items.empty() && std::ranges::all_of(items, [](const node& item) { return item.is_table(); })) {
            auto& first = items.front().comments();
            first.insert(first.begin(), value.comments().begin(), value.comments().end());
            value.comments().clear();
            value.as_array_fmt(std::nothrow).fmt = ::toml::array_format::array_of_tables;
        }
    }
}

inline std::expected<std::string, std::string> emit(const node& root) {
    if (!root.is_table()) return std::unexpected("a TOML document must be a table");
    node prepared = root;
    prepare_arrays(prepared);
    auto output = ::toml::format(prepared, ::toml::spec::v(1, 0, 0));
    auto parsed = parse_document(output);
    if (!parsed) return std::unexpected("cannot serialize TOML: " + parsed.error());
    if (!same_tree(root, *parsed)) return std::unexpected("TOML serialization changed a value");
    if (!same_comments(prepared, *parsed)) return std::unexpected("cannot serialize TOML comments without losing their association");
    return output;
}

} // namespace sculk::reflection::toml::detail
