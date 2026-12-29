// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"
#include "sculk/reflection/toml/detail/common.hpp"

namespace sculk::reflection::toml::detail {

template <typename T>
bool matches_exact(const node& input) {
    using V = std::remove_cvref_t<T>;
    if constexpr (
        (traits::renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value) && !has_custom<V>
    )
        return matches_exact<decltype(std::declval<V&>().storage())>(input);
    else if constexpr (has_custom<V> && extended::representation<serializer, V>().first == extended::conversion_kind::any_number)
        return input.is_integer() || input.is_floating();
    else if constexpr (has_custom<V>) return matches_exact<extended::representation_t<serializer, V>>(input);
    else if constexpr (traits::optional_traits<V>::value) return matches_exact<typename V::value_type>(input);
    else if constexpr (std::same_as<V, bool>) return input.is_boolean();
    else if constexpr (std::is_integral_v<V>) return input.is_integer();
    else if constexpr (std::is_floating_point_v<V>) return input.is_floating();
    else if constexpr (std::same_as<V, std::string> || extended::string_convertible<V>) return input.is_string();
    else if constexpr (std::is_enum_v<V>) return input.is_string() || input.is_integer();
    else if constexpr (std::same_as<V, ::toml::local_date>) return input.is_local_date();
    else if constexpr (std::same_as<V, ::toml::local_time>) return input.is_local_time();
    else if constexpr (std::same_as<V, ::toml::local_datetime>) return input.is_local_datetime();
    else if constexpr (std::same_as<V, ::toml::offset_datetime>) return input.is_offset_datetime();
    else if constexpr (
        traits::sequence_traits<V>::value || traits::vector_bool_traits<V>::value || traits::tuple_traits<V>::value
        || traits::valarray_traits<V>::value || extended::sequence<V>
    )
        return input.is_array();
    else if constexpr (extended::associative<V> || (std::is_aggregate_v<V> && std::is_class_v<V> && !std::same_as<V, std::monostate>))
        return input.is_table();
    else return false;
}

template <typename T>
void read_custom_comments(T& value, const node& input, const deserialization_options& opts) {
    using V = std::remove_cvref_t<T>;
    if constexpr (annotated_traits<V>::value) {
        std::vector<std::string> comments;
        if (!opts.ignore_comments) {
            auto append_comments = [&](const auto& source) {
                for (const auto& comment : source) {
                    std::string_view text(comment);
                    if (text.starts_with('#')) text.remove_prefix(1);
                    if (text.starts_with(' ')) text.remove_prefix(1);
                    if (text.ends_with('\n')) text.remove_suffix(1);
                    comments.emplace_back(text);
                }
            };
            append_comments(input.comments());
            using Stored = std::remove_cvref_t<decltype(value.storage())>;
            if constexpr (traits::sequence_traits<Stored>::value) {
                using Element = typename Stored::value_type;
                if constexpr (!annotated_traits<Element>::value) {
                    if (input.is_array() && input.as_array_fmt(std::nothrow).fmt == ::toml::array_format::array_of_tables
                        && !input.as_array(std::nothrow).empty())
                        append_comments(input.as_array(std::nothrow).front().comments());
                }
            }
        }
        value.set_comments(comments);
    }
}

template <typename T, typename F>
result_t<> read(T& value, const node& input, const deserialization_options& opts, F& formatter) {
    using V = std::remove_cvref_t<T>;
    if constexpr (
        (traits::renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value) && !has_custom<V>
    ) {
        auto result = read(value.storage(), input, opts, formatter);
        if constexpr (annotated_traits<V>::value)
            if (result) read_custom_comments(value, input, opts);
        if constexpr (ranged_traits<V>::value) {
            if (result) value.fix_range();
        }
        if constexpr (dispatcher_traits<V>::value) {
            if (result) value.call();
        }
        return result;
    } else if constexpr (has_custom<V> && extended::representation<serializer, V>().first == extended::conversion_kind::any_number) {
        if (!input.is_integer() && !input.is_floating()) return std::unexpected(error_info{error_code::type_mismatch, "expected a TOML number"});
        char                 buffer[128];
        std::to_chars_result formatted{};
        // The end pointer is one past the fixed-size buffer.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        if (input.is_integer()) formatted = std::to_chars(buffer, buffer + sizeof(buffer), input.as_integer(std::nothrow));
        else {
            auto number = input.as_floating(std::nothrow);
            if (!std::isfinite(number)) return std::unexpected(error_info{error_code::invalid_value, "non-finite TOML number cannot use any_number"});
            formatted = std::to_chars(buffer, buffer + sizeof(buffer), number, std::chars_format::general, std::numeric_limits<double>::max_digits10);
        }
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        if (formatted.ec != std::errc{}) return std::unexpected(error_info{error_code::conversion_error, "cannot format TOML number"});
        auto converted = serializer<V>::from_any_number(std::string_view(buffer, static_cast<std::size_t>(formatted.ptr - buffer)));
        if (!converted) return std::unexpected(error_info{error_code::conversion_error, "custom TOML conversion failed"});
        value = std::move(*converted);
        if constexpr (annotated_traits<V>::value) read_custom_comments(value, input, opts);
        return {};
    } else if constexpr (has_custom<V>) {
        using R = extended::representation_t<serializer, V>;
        R representation{};
        if (auto result = read(representation, input, opts, formatter); !result) return result;
        auto converted = extended::from_representation<serializer, V>(representation);
        if (!converted) return std::unexpected(error_info{error_code::conversion_error, "custom TOML conversion failed"});
        value = std::move(*converted);
        if constexpr (annotated_traits<V>::value) read_custom_comments(value, input, opts);
        return {};
    } else if constexpr (traits::optional_traits<V>::value) {
        auto candidate = value;
        if (!candidate) candidate.emplace();
        if (auto result = read(*candidate, input, opts, formatter); !result) return result;
        value = std::move(candidate);
        return {};
    } else if constexpr (traits::variant_traits<V>::value) {
        result_t<> result  = std::unexpected(error_info{error_code::type_mismatch, "no TOML variant alternative matched"});
        auto       attempt = [&]<std::size_t I>(bool strict) {
            using A = std::variant_alternative_t<I, V>;
            if (result) return;
            if (strict && !matches_exact<A>(input)) return;
            A candidate{};
            if (read(candidate, input, opts, formatter)) {
                value.template emplace<I>(std::move(candidate));
                result = {};
            }
        };
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (attempt.template operator()<I>(true), ...);
            (attempt.template operator()<I>(false), ...);
        }(std::make_index_sequence<std::variant_size_v<V>>{});
        return result;
    } else if constexpr (std::same_as<V, std::monostate> || std::same_as<V, std::nullptr_t>) {
        return std::unexpected(error_info{error_code::type_mismatch, "TOML has no null value"});
    } else if constexpr (std::same_as<V, bool>) {
        if (!input.is_boolean()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML boolean"});
        value = input.as_boolean(std::nothrow);
        return {};
    } else if constexpr (std::same_as<V, std::string> || extended::string_convertible<V>) {
        if (!input.is_string()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML string"});
        value = input.as_string(std::nothrow);
        return {};
    } else if constexpr (std::is_integral_v<V>) {
        if (!input.is_integer()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML integer"});
        if (!fits_cpp_integer<V>(input.as_integer(std::nothrow)))
            return std::unexpected(error_info{error_code::value_out_of_range, "TOML integer is out of range"});
        value = static_cast<V>(input.as_integer(std::nothrow));
        return {};
    } else if constexpr (std::is_floating_point_v<V>) {
        if (!input.is_floating() && !input.is_integer()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML number"});
        const auto number = input.is_floating() ? input.as_floating(std::nothrow) : static_cast<double>(input.as_integer(std::nothrow));
        if (std::isfinite(number) && (number > std::numeric_limits<V>::max() || number < std::numeric_limits<V>::lowest()))
            return std::unexpected(error_info{error_code::value_out_of_range, "TOML floating-point value is out of range"});
        value = static_cast<V>(number);
        return {};
    } else if constexpr (std::is_enum_v<V>) {
        if (input.is_string()) {
            auto result = enum_detail::from_name<V>(input.as_string(std::nothrow), opts.enum_cast_case_sensitive);
            if (!result) return std::unexpected(error_info{error_code::invalid_value, "invalid TOML enum name"});
            value = *result;
            return {};
        }
        using U = std::underlying_type_t<V>;
        if (!input.is_integer()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML enum name or integer"});
        auto number = input.as_integer(std::nothrow);
        if constexpr (std::same_as<U, bool>) {
            if (number != 0 && number != 1) return std::unexpected(error_info{error_code::value_out_of_range, "TOML enum integer is out of range"});
        } else if (!fits_cpp_integer<U>(number))
            return std::unexpected(error_info{error_code::value_out_of_range, "TOML enum integer is out of range"});
        value = static_cast<V>(static_cast<U>(number));
        return {};
    } else if constexpr (std::same_as<V, ::toml::local_date>) {
        if (!input.is_local_date()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML local date"});
        value = input.as_local_date(std::nothrow);
        return {};
    } else if constexpr (std::same_as<V, ::toml::local_time>) {
        if (!input.is_local_time()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML local time"});
        if (input.as_local_time_fmt(std::nothrow).subsecond_precision > 9)
            return std::unexpected(error_info{error_code::value_out_of_range, "TOML time exceeds nanosecond precision"});
        value = input.as_local_time(std::nothrow);
        return {};
    } else if constexpr (std::same_as<V, ::toml::local_datetime>) {
        if (!input.is_local_datetime()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML local datetime"});
        if (input.as_local_datetime_fmt(std::nothrow).subsecond_precision > 9)
            return std::unexpected(error_info{error_code::value_out_of_range, "TOML datetime exceeds nanosecond precision"});
        value = input.as_local_datetime(std::nothrow);
        return {};
    } else if constexpr (std::same_as<V, ::toml::offset_datetime>) {
        if (!input.is_offset_datetime()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML offset datetime"});
        if (input.as_offset_datetime_fmt(std::nothrow).subsecond_precision > 9)
            return std::unexpected(error_info{error_code::value_out_of_range, "TOML datetime exceeds nanosecond precision"});
        value = input.as_offset_datetime(std::nothrow);
        return {};
    } else if constexpr (extended::sequence<V>) {
        if (!input.is_array()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML array"});
        V           candidate = extended::empty_like(value);
        auto        cursor    = extended::sequence_cursor(candidate);
        auto        existing  = value.begin();
        std::size_t index{};
        for (const auto& item : input.as_array(std::nothrow)) {
            typename V::value_type element{};
            if (existing != value.end()) element = *existing++;
            if (auto result = read(element, item, opts, formatter); !result)
                return std::unexpected(reflection::detail::at_index(std::move(result.error()), index));
            extended::append(candidate, cursor, std::move(element));
            ++index;
        }
        value = std::move(candidate);
        return {};
    } else if constexpr (traits::valarray_traits<V>::value) {
        if (!input.is_array()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML array"});
        const auto& array = input.as_array(std::nothrow);
        V           candidate{};
        candidate.resize(array.size());
        for (std::size_t i = 0; i < array.size(); ++i) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- both indices are bounded by array.size().
            if (auto result = read(candidate[i], array[i], opts, formatter); !result)
                return std::unexpected(reflection::detail::at_index(std::move(result.error()), i));
        }
        value = std::move(candidate);
        return {};
    } else if constexpr (traits::sequence_traits<V>::value || traits::vector_bool_traits<V>::value || traits::tuple_traits<V>::value) {
        if (!input.is_array()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML array"});
        const auto& array     = input.as_array(std::nothrow);
        V           candidate = value;
        if constexpr (traits::vector_bool_traits<V>::value || (traits::sequence_traits<V>::value && requires { candidate.resize(array.size()); }))
            candidate.resize(array.size());
        else if constexpr (traits::sequence_traits<V>::value) {
            if (candidate.size() != array.size()) return std::unexpected(error_info{error_code::invalid_value, "incorrect TOML array length"});
        } else if (std::tuple_size_v<V> != array.size()) return std::unexpected(error_info{error_code::invalid_value, "incorrect TOML array length"});
        // The candidate was resized or its size checked against the input array.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        for (std::size_t i = 0; i < array.size(); ++i) {
            result_t<> result;
            if constexpr (traits::vector_bool_traits<V>::value) {
                bool element{};
                result = read(element, array[i], opts, formatter);
                if (result) candidate[i] = element;
            } else if constexpr (traits::sequence_traits<V>::value) result = read(candidate[i], array[i], opts, formatter);
            else {
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    ((i == I ? static_cast<void>(result = read(std::get<I>(candidate), array[i], opts, formatter)) : void()), ...);
                }(std::make_index_sequence<std::tuple_size_v<V>>{});
            }
            // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            if (!result) return std::unexpected(reflection::detail::at_index(std::move(result.error()), i));
        }
        value = std::move(candidate);
        return {};
    } else if constexpr (extended::associative<V>) {
        if (!input.is_table()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML table"});
        V candidate = extended::empty_like(value);
        for (const auto& [key, child] : input.as_table(std::nothrow)) {
            if constexpr (traits::map_traits<V>::value) {
                auto& field = candidate[key];
                if (auto result = read(field, child, opts, formatter); !result)
                    return std::unexpected(reflection::detail::at_path(std::move(result.error()), key));
            } else {
                auto converted = extended::key_from_string<serializer, typename V::key_type>(key, opts.enum_cast_case_sensitive);
                if (!converted) return std::unexpected(reflection::detail::at_path(error_info{error_code::invalid_value, "invalid TOML key"}, key));
                auto [it, inserted] = candidate.emplace(std::move(*converted), typename V::mapped_type{});
                if (!inserted)
                    return std::unexpected(reflection::detail::at_path(error_info{error_code::duplicate_key, "duplicate converted TOML key"}, key));
                if (auto result = read(it->second, child, opts, formatter); !result)
                    return std::unexpected(reflection::detail::at_path(std::move(result.error()), key));
            }
        }
        value = std::move(candidate);
        return {};
    } else if constexpr (std::is_aggregate_v<V> && std::is_class_v<V>) {
        if (!input.is_table()) return std::unexpected(error_info{error_code::type_mismatch, "expected TOML table"});
        constexpr auto count = aggregate::count<V>();
        static_assert(traits::unique_field_names<V>(std::make_index_sequence<count>{}), "TOML fields must have distinct names");
        auto names = traits::formatted_field_names<V>(formatter, std::make_index_sequence<count>{});
        if (!names) return std::unexpected(error_info{error_code::invalid_value, names.error()});
        auto        fields = aggregate::fields(value);
        const auto& table  = input.as_table(std::nothrow);
        result_t<>  errors;
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (
                [&] {
                    auto& field = *aggregate::pointer_at<I>(fields);
                    auto  found = table.find(std::get<I>(*names));
                    if (found == table.end()) {
                        if constexpr (accepts_absent<decltype(field)>()) reset_absent(field);
                        else if (opts.check_missing_fields)
                            traits::append_error(
                                errors,
                                reflection::detail::at_path(
                                    error_info{error_code::missing_field, "missing field: " + std::get<I>(*names)},
                                    std::get<I>(*names)
                                )
                            );
                    } else if (auto result = read(field, found->second, opts, formatter); !result) {
                        traits::append_error(errors, reflection::detail::at_path(std::move(result.error()), std::get<I>(*names)));
                    }
                }(),
                ...);
        }(std::make_index_sequence<count>{});
        if (opts.check_unknown_fields) {
            for (const auto& [key, child] : table) {
                (void)child;
                if (std::find(names->begin(), names->end(), key) == names->end())
                    traits::append_error(errors, reflection::detail::at_path(error_info{error_code::unknown_field, "unknown TOML field"}, key));
            }
        }
        return errors;
    } else static_assert(!sizeof(V), "This type is not supported by TOML reflection");
}

} // namespace sculk::reflection::toml::detail
