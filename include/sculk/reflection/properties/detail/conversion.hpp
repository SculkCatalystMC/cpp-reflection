// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/annotated.hpp"
#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/dispatcher.hpp"
#include "sculk/reflection/properties/detail/document.hpp"
#include "sculk/reflection/properties/options.hpp"
#include "sculk/reflection/properties/serializer.hpp"
#include "sculk/reflection/ranged.hpp"
#include "sculk/reflection/utils/string_utils.hpp"
#include <charconv>
#include <cmath>

namespace sculk::reflection::properties::detail {

namespace adapters  = reflection::detail::adapters;
namespace aggregate = reflection::detail::aggregate::detail;

template <typename T>
struct annotated_type : std::false_type {};
template <typename T, fixed_string... C>
struct annotated_type<annotated<T, C...>> : std::true_type {};
template <typename T>
struct ranged_type : std::false_type {};
template <typename T, fixed_number<T> Min, fixed_number<T> Max>
struct ranged_type<ranged<T, Min, Max>> : std::true_type {};
template <typename T>
struct dispatcher_type : std::false_type {};
template <typename T, concepts::is_dispatcher_listener<T> L, bool C>
struct dispatcher_type<dispatcher<T, L, C>> : std::true_type {};

template <typename T>
constexpr bool wrapper = adapters::renamed_traits<T>::value || annotated_type<T>::value || ranged_type<T>::value || dispatcher_type<T>::value;

template <typename T>
concept custom_string = !std::is_arithmetic_v<T> && requires(const T& value, std::string_view text) {
    { serializer<T>::to_string(value) } -> std::convertible_to<std::string>;
    { serializer<T>::from_string(text) } -> std::convertible_to<std::optional<T>>;
};

template <typename T>
consteval bool accepts_absent() {
    using V = std::remove_cvref_t<T>;
    if constexpr (wrapper<V>) return accepts_absent<decltype(std::declval<V&>().storage())>();
    else return adapters::optional_traits<V>::value || adapters::variant_traits<V>::has_monostate;
}

template <typename T>
std::expected<void, std::string> read_value(T& target, std::string_view text, const deserialization_options& opts) {
    using V = std::remove_cvref_t<T>;
    if constexpr (custom_string<V>) {
        std::optional<V> candidate = serializer<V>::from_string(text);
        if (!candidate) return std::unexpected("custom properties deserializer rejected value");
        target = std::move(*candidate);
        return {};
    } else if constexpr (wrapper<V>) {
        auto result = read_value(target.storage(), text, opts);
        if (result) {
            if constexpr (ranged_type<V>::value) target.fix_range();
            if constexpr (dispatcher_type<V>::value) target.call();
        }
        return result;
    } else if constexpr (adapters::optional_traits<V>::value) {
        if (text.empty()) {
            target.reset();
            return {};
        }
        typename V::value_type candidate{};
        if (auto result = read_value(candidate, text, opts); !result) return result;
        target = std::move(candidate);
        return {};
    } else if constexpr (adapters::variant_traits<V>::value) {
        if (text.empty() && adapters::variant_traits<V>::has_monostate) {
            adapters::set_monostate(target);
            return {};
        }
        std::expected<void, std::string> status  = std::unexpected("no variant alternative matched");
        auto                             attempt = [&]<std::size_t I>() {
            if (status) return;
            using Alternative = std::variant_alternative_t<I, V>;
            Alternative candidate{};
            if (read_value(candidate, text, opts)) {
                target.template emplace<I>(std::move(candidate));
                status = {};
            }
        };
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (attempt.template operator()<I>(), ...);
        }(std::make_index_sequence<std::variant_size_v<V>>{});
        return status;
    } else if constexpr (std::same_as<V, std::monostate>) {
        if (!text.empty()) return std::unexpected("expected an empty value");
        target = {};
        return {};
    } else if constexpr (std::same_as<V, std::string>) {
        target.assign(text);
        return {};
    } else if constexpr (std::same_as<V, bool>) {
        if (text == "true") target = true;
        else if (text == "false") target = false;
        else return std::unexpected("expected true or false");
        return {};
    } else if constexpr (std::is_arithmetic_v<V>) {
        auto result = string_utils::str_to_num<V>(text);
        if (!result) return std::unexpected("invalid or out-of-range number");
        if constexpr (std::is_floating_point_v<V>)
            if (!std::isfinite(*result)) return std::unexpected("non-finite number");
        target = *result;
        return {};
    } else if constexpr (std::is_enum_v<V>) {
        auto result = string_utils::str_to_enum<V, true>(text, opts.enum_cast_case_sensitive);
        if (!result) return std::unexpected("invalid enum value");
        target = *result;
        return {};
    } else {
        static_assert(!sizeof(V), "properties fields must be simple scalar values");
    }
}

template <typename T>
std::expected<std::string, std::string> write_value(const T& value, const serialization_options& opts) {
    using V = std::remove_cvref_t<T>;
    if constexpr (custom_string<V>) return std::string(serializer<V>::to_string(value));
    else if constexpr (wrapper<V>) return write_value(value.storage(), opts);
    else if constexpr (adapters::optional_traits<V>::value) {
        if (!value) return std::string{};
        return write_value(*value, opts);
    } else if constexpr (adapters::variant_traits<V>::value) {
        if (value.valueless_by_exception()) return std::unexpected("variant has no value");
        return std::visit([&](const auto& item) { return write_value(item, opts); }, value);
    } else if constexpr (std::same_as<V, std::monostate>) return std::string{};
    else if constexpr (std::same_as<V, std::string>) return value;
    else if constexpr (std::same_as<V, bool>) return std::string(value ? "true" : "false");
    else if constexpr (std::is_enum_v<V>) {
        if (opts.enum_cast_prefer_string)
            if (auto name = string_utils::enum_to_str(value)) return *name;
        if constexpr (std::same_as<std::underlying_type_t<V>, bool>) return std::string(std::to_underlying(value) ? "1" : "0");
        else return write_value(std::to_underlying(value), opts);
    } else if constexpr (std::is_arithmetic_v<V>) {
        if constexpr (std::is_floating_point_v<V>)
            if (!std::isfinite(value)) return std::unexpected("non-finite number");
        char buffer[128];
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic) -- the offset is the buffer size.
        auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), value);
        if (error != std::errc{}) return std::unexpected("cannot format number");
        return std::string(buffer, end);
    } else {
        static_assert(!sizeof(V), "properties fields must be simple scalar values");
    }
}

template <typename T>
void set_comments(T& target, const std::vector<std::string>& values) {
    using V = std::remove_cvref_t<T>;
    if constexpr (annotated_type<V>::value) target.set_comments(values);
    else if constexpr (wrapper<V>) set_comments(target.storage(), values);
}

template <typename T>
std::vector<std::string> get_comments(const T& value) {
    using V = std::remove_cvref_t<T>;
    if constexpr (annotated_type<V>::value) return value.get_comments();
    else if constexpr (wrapper<V>) return get_comments(value.storage());
    else return {};
}

template <typename T, typename F>
std::expected<void, std::string> read_object(T& value, const document& doc, const deserialization_options& opts, F& formatter) {
    static_assert(std::is_aggregate_v<T> && std::is_class_v<T>, "properties root must be an aggregate object");
    constexpr auto count = aggregate::count<T>();
    static_assert(adapters::unique_field_names<T>(std::make_index_sequence<count>{}), "properties fields must have distinct names");
    auto names = adapters::formatted_field_names<T>(formatter, std::make_index_sequence<count>{});
    if (!names) return std::unexpected(names.error());
    auto                             fields = aggregate::fields(value);
    std::expected<void, std::string> errors;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (
            [&] {
                auto& field = *aggregate::pointer_at<I>(fields);
                auto* item  = find(doc, std::get<I>(*names));
                if (!item) {
                    if constexpr (accepts_absent<decltype(field)>()) {
                        if (auto result = read_value(field, {}, opts); !result)
                            adapters::append_error(errors, "field '" + std::get<I>(*names) + "': " + result.error());
                    } else if (opts.check_missing_fields) adapters::append_error(errors, "missing field: " + std::get<I>(*names));
                    return;
                }
                auto result = read_value(field, item->value, opts);
                if (!result) adapters::append_error(errors, "field '" + std::get<I>(*names) + "': " + result.error());
                else set_comments(field, opts.ignore_comments ? std::vector<std::string>{} : comments(item->prefix));
            }(),
            ...);
    }(std::make_index_sequence<count>{});
    if (opts.check_unknown_fields) {
        for (const auto& item : doc.entries) {
            bool known = false;
            for (const auto& name : *names)
                if (name == item.key) {
                    known = true;
                    break;
                }
            if (!known) adapters::append_error(errors, "unknown field: " + item.key);
        }
    }
    return errors;
}

template <typename T, typename F>
std::expected<void, std::string>
write_object(const T& value, document& doc, const serialization_options& opts, F& formatter, bool preserve_comments) {
    static_assert(std::is_aggregate_v<T> && std::is_class_v<T>, "properties root must be an aggregate object");
    constexpr auto count = aggregate::count<T>();
    static_assert(adapters::unique_field_names<T>(std::make_index_sequence<count>{}), "properties fields must have distinct names");
    auto names = adapters::formatted_field_names<T>(formatter, std::make_index_sequence<count>{});
    if (!names) return std::unexpected(names.error());
    auto                             fields = aggregate::fields(value);
    std::expected<void, std::string> status;
    [&]<std::size_t... I>(std::index_sequence<I...>) {
        (
            [&] {
                if (!status) return;
                const auto& field   = *aggregate::pointer_at<I>(fields);
                auto        encoded = write_value(field, opts);
                if (!encoded) {
                    status = std::unexpected("field '" + std::get<I>(*names) + "': " + encoded.error());
                    return;
                }
                if (!valid_utf8(std::get<I>(*names)) || !valid_utf8(*encoded)) {
                    status = std::unexpected("field '" + std::get<I>(*names) + "': invalid UTF-8");
                    return;
                }
                auto* item = find(doc, std::get<I>(*names));
                if (!item) {
                    auto prefix = comment_prefix(get_comments(field));
                    if (!opts.ignore_comments && !valid_utf8(prefix)) {
                        status = std::unexpected("field '" + std::get<I>(*names) + "': comment contains invalid UTF-8");
                        return;
                    }
                    doc.entries.push_back({std::get<I>(*names), std::move(*encoded), std::move(prefix)});
                } else {
                    item->value = std::move(*encoded);
                    if (!preserve_comments) {
                        auto prefix = comment_prefix(get_comments(field));
                        if (!opts.ignore_comments && !valid_utf8(prefix)) {
                            status = std::unexpected("field '" + std::get<I>(*names) + "': comment contains invalid UTF-8");
                            return;
                        }
                        item->prefix = std::move(prefix);
                    }
                }
            }(),
            ...);
    }(std::make_index_sequence<count>{});
    return status;
}

} // namespace sculk::reflection::properties::detail
