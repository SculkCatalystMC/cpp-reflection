// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/detail/enum.hpp"
#include "sculk/reflection/json/detail/serializer.hpp"
#include "sculk/reflection/json/options.hpp"
#include "sculk/reflection/result.hpp"

#include <simdjson.h>

#include <cmath>
#include <expected>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_set>
#include <utility>

namespace sculk::reflection::json::detail {

namespace aggregate = reflection::detail::aggregate::detail;
using reflection::detail::adapters::field_name;
using reflection::detail::adapters::map_traits;
using reflection::detail::adapters::optional_traits;
using reflection::detail::adapters::renamed_traits;
using reflection::detail::adapters::sequence_traits;
using reflection::detail::adapters::tuple_traits;
using reflection::detail::adapters::unique_field_names;
using reflection::detail::adapters::variant_traits;
using reflection::detail::adapters::vector_bool_traits;

inline std::unexpected<error_info> json_error(simdjson::error_code error) {
    return std::unexpected(error_info{error_code::type_mismatch, std::string(simdjson::error_message(error))});
}

inline std::unexpected<error_info> type_error(std::string message) {
    return std::unexpected(error_info{error_code::type_mismatch, std::move(message)});
}

inline std::unexpected<error_info> invalid_error(std::string message) {
    return std::unexpected(error_info{error_code::invalid_value, std::move(message)});
}

inline std::unexpected<error_info> range_error(std::string message) {
    return std::unexpected(error_info{error_code::value_out_of_range, std::move(message)});
}

inline std::unexpected<error_info> custom_error(std::string message) {
    return std::unexpected(error_info{error_code::conversion_error, std::move(message)});
}

inline std::unexpected<error_info> numeric_error(simdjson::error_code error) {
    if (error == simdjson::NUMBER_OUT_OF_RANGE) return range_error(std::string(simdjson::error_message(error)));
    return json_error(error);
}

inline bool valid_number_token(std::string_view token) {
    while (!token.empty() && (token.back() == ' ' || token.back() == '\t' || token.back() == '\r' || token.back() == '\n')) token.remove_suffix(1);
    std::size_t i = 0;
    // Every subscript is guarded by i < token.size() or follows a nonempty check.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (i < token.size() && token[i] == '-') ++i;
    if (i == token.size()) return false;
    auto digit = [](char c) { return c >= '0' && c <= '9'; };
    if (token[i] == '0') ++i;
    else {
        if (token[i] < '1' || token[i] > '9') return false;
        while (i < token.size() && digit(token[i])) ++i;
    }
    if (i < token.size() && token[i] == '.') {
        ++i;
        const auto start = i;
        while (i < token.size() && digit(token[i])) ++i;
        if (i == start) return false;
    }
    if (i < token.size() && (token[i] == 'e' || token[i] == 'E')) {
        ++i;
        if (i < token.size() && (token[i] == '+' || token[i] == '-')) ++i;
        const auto start = i;
        while (i < token.size() && digit(token[i])) ++i;
        if (i == start) return false;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return i == token.size();
}

inline result_t<> validate_ignored(simdjson::ondemand::value& input) {
    simdjson::ondemand::json_type type{};
    if (auto error = input.type().get(type)) return json_error(error);
    switch (type) {
    case simdjson::ondemand::json_type::object: {
        simdjson::ondemand::object object;
        if (auto error = input.get_object().get(object)) return json_error(error);
        for (auto field_result : object) {
            simdjson::ondemand::field field;
            if (auto error = std::move(field_result).get(field)) return json_error(error);
            std::string_view key;
            if (auto error = field.unescaped_key().get(key)) return json_error(error);
            if (auto result = validate_ignored(field.value()); !result) return result;
        }
        return {};
    }
    case simdjson::ondemand::json_type::array: {
        simdjson::ondemand::array array;
        if (auto error = input.get_array().get(array)) return json_error(error);
        for (auto item_result : array) {
            simdjson::ondemand::value item;
            if (auto error = std::move(item_result).get(item)) return json_error(error);
            if (auto result = validate_ignored(item); !result) return result;
        }
        return {};
    }
    case simdjson::ondemand::json_type::number:
        if (!valid_number_token(input.raw_json_token())) return invalid_error("invalid JSON number");
        return {};
    case simdjson::ondemand::json_type::string: {
        std::string_view text;
        if (auto error = input.get_string().get(text)) return json_error(error);
        return {};
    }
    case simdjson::ondemand::json_type::boolean: {
        bool value{};
        if (auto error = input.get_bool().get(value)) return json_error(error);
        return {};
    }
    case simdjson::ondemand::json_type::null: {
        bool value{};
        if (auto error = input.is_null().get(value)) return json_error(error);
        if (!value) return invalid_error("invalid JSON null");
        return {};
    }
    default:
        return invalid_error("invalid JSON value");
    }
}

template <typename T, typename Input, typename F>
result_t<> read_value(T& target, Input& input, const deserialization_options& opts, F& formatter);

template <typename T>
consteval bool accepts_absent() {
    using V = std::remove_cvref_t<T>;
    if constexpr (custom_count<V> != 0) return false;
    else if constexpr (renamed_traits<V>::value || annotated_traits<V>::value) return accepts_absent<typename V::value_type>();
    else if constexpr (dispatcher_traits<V>::value) return accepts_absent<typename V::storage_type>();
    else return optional_traits<V>::value || variant_traits<V>::has_monostate;
}
template <typename T>
void reset_absent(T& target) {
    using V = std::remove_cvref_t<T>;
    if constexpr (custom_count<V> != 0) return;
    else if constexpr (renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value) reset_absent(target.storage());
    else if constexpr (optional_traits<V>::value) target.reset();
    else if constexpr (variant_traits<V>::has_monostate) reflection::detail::adapters::set_monostate(target);
}

template <typename T, typename F>
result_t<> read_fragment(T& target, std::string_view text, const deserialization_options& opts, F& formatter) {
    simdjson::padded_string padded(text);
    if (!padded.data()) return std::unexpected(error_info{error_code::parse_error, "failed to allocate JSON input buffer"});
    simdjson::ondemand::parser   parser;
    simdjson::ondemand::document document;
    if (auto error = parser.iterate(padded).get(document)) return json_error(error);
    if (auto result = read_value(target, document, opts, formatter); !result) return result;
    if (!document.at_end()) return std::unexpected(error_info{error_code::parse_error, "trailing content after JSON value"});
    return {};
}

template <std::size_t I, typename Fields, typename F>
void read_object_field(
    Fields&                        fields,
    simdjson::ondemand::field&     field,
    bool&                          seen,
    result_t<>&                    status,
    const deserialization_options& opts,
    F&                             formatter
) {
    bool is_null{};
    if (auto error = field.value().is_null().get(is_null)) status = json_error(error);
    else if (is_null) {
        reset_absent(*aggregate::pointer_at<I>(fields));
        if constexpr (!accepts_absent<decltype(*aggregate::pointer_at<I>(fields))>()) seen = false;
    } else {
        std::string_view raw;
        if (auto raw_error = field.value().raw_json().get(raw)) status = json_error(raw_error);
        else status = read_fragment(*aggregate::pointer_at<I>(fields), raw, opts, formatter);
    }
}

template <std::size_t I, typename Fields, typename Names>
void check_missing_field(Fields& fields, const Names& names, bool seen, result_t<>& status, const deserialization_options& opts) {
    if (seen) return;
    if constexpr (accepts_absent<decltype(*aggregate::pointer_at<I>(fields))>()) reset_absent(*aggregate::pointer_at<I>(fields));
    else if (opts.check_missing_fields)
        reflection::detail::adapters::append_error(
            status,
            reflection::detail::at_path(error_info{error_code::missing_field, "missing field: " + std::get<I>(names)}, std::get<I>(names))
        );
}

template <typename T, typename Input>
result_t<> read_integer(T& target, Input& input) {
    simdjson::ondemand::json_type type{};
    if (const auto type_status = input.type().get(type)) return json_error(type_status);
    if (type != simdjson::ondemand::json_type::number) return type_error("expected JSON number");
    using Wide = std::conditional_t<std::is_signed_v<T>, std::int64_t, std::uint64_t>;
    Wide       number{};
    const auto error = input.template get<Wide>().get(number);
    if (error) return numeric_error(error);
    if (!std::in_range<T>(number)) return range_error("integer is outside the target type's range");
    target = static_cast<T>(number);
    return {};
}

template <typename T, typename Input, typename F>
result_t<> read_value(T& target, Input& input, const deserialization_options& opts, F& formatter) {
    using V = std::remove_cvref_t<T>;
    static_assert(
        std::is_arithmetic_v<V> || std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate> || custom_count<V> <= 1,
        "JSON serializer must define at most one conversion pair"
    );
    if constexpr ((renamed_traits<V>::value || annotated_traits<V>::value) && custom_count<V> == 0) {
        return read_value(target.storage(), input, opts, formatter);
    } else if constexpr (ranged_traits<V>::value && custom_count<V> == 0) {
        if (auto result = read_value(target.storage(), input, opts, formatter); !result) return result;
        target.fix_range();
        return {};
    } else if constexpr (dispatcher_traits<V>::value && custom_count<V> == 0) {
        if (auto result = read_value(target.storage(), input, opts, formatter); !result) return result;
        target.call();
        return {};
    } else if constexpr (optional_traits<V>::value && custom_count<V> == 0) {
        bool is_null{};
        if (auto error = input.is_null().get(is_null)) return json_error(error);
        if (is_null) {
            target.reset();
            return {};
        }
        auto candidate = target;
        if (!candidate) candidate.emplace();
        if (auto result = read_value(*candidate, input, opts, formatter); !result) return result;
        target = std::move(candidate);
        return {};
    } else if constexpr (variant_traits<V>::value && custom_count<V> == 0) {
        simdjson::ondemand::json_type type{};
        if (auto error = input.type().get(type)) return json_error(error);
        std::string_view raw;
        if (auto error = input.raw_json().get(raw)) return json_error(error);
        if (type == simdjson::ondemand::json_type::null && variant_traits<V>::has_monostate) {
            bool                         valid{};
            simdjson::padded_string      padded(raw);
            simdjson::ondemand::parser   parser;
            simdjson::ondemand::document document;
            if (auto error = parser.iterate(padded).get(document)) return json_error(error);
            if (auto error = document.is_null().get(valid)) return json_error(error);
            if (!valid) return invalid_error("invalid JSON null");
            reflection::detail::adapters::set_monostate(target);
            return {};
        }
        const bool floating = raw.find_first_of(".eE") != std::string_view::npos;
        result_t<> status   = std::unexpected(error_info{error_code::type_mismatch, "no variant alternative matched"});
        auto       attempt  = [&]<std::size_t I>(bool strict) {
            using Alternative = std::variant_alternative_t<I, V>;
            if (status) return;
            if (strict) {
                if constexpr (std::same_as<Alternative, bool>) {
                    if (type != simdjson::ondemand::json_type::boolean) return;
                } else if constexpr (std::is_floating_point_v<Alternative>) {
                    if (type != simdjson::ondemand::json_type::number || !floating) return;
                } else if constexpr (std::is_integral_v<Alternative>) {
                    if (type != simdjson::ondemand::json_type::number || floating) return;
                } else return;
            }
            Alternative candidate{};
            if (read_fragment(candidate, raw, opts, formatter)) {
                target.template emplace<I>(std::move(candidate));
                status = {};
            }
        };
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (attempt.template operator()<I>(true), ...);
            (attempt.template operator()<I>(false), ...);
        }(std::make_index_sequence<std::variant_size_v<V>>{});
        return status;
    } else if constexpr (std::same_as<V, bool>) {
        if (auto error = input.get_bool().get(target)) return json_error(error);
        return {};
    } else if constexpr (std::is_integral_v<V>) {
        return read_integer(target, input);
    } else if constexpr (std::is_floating_point_v<V>) {
        double number{};
        if (auto error = input.get_double().get(number)) return numeric_error(error);
        const auto candidate = static_cast<V>(number);
        if (!std::isfinite(number) || !std::isfinite(candidate)) return range_error("number is outside the target type's range");
        target = candidate;
        return {};
    } else if constexpr (std::same_as<V, std::string> && custom_count<V> == 0) {
        std::string_view text;
        if (auto error = input.get_string().get(text)) return json_error(error);
        target.assign(text);
        return {};
    } else if constexpr (std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>) {
        bool is_null{};
        if (auto error = input.is_null().get(is_null)) return json_error(error);
        if (!is_null) return type_error("expected null");
        if constexpr (std::same_as<V, std::nullptr_t>) target = nullptr;
        else target = {};
        return {};
    } else if constexpr (
        custom_boolean<V> || custom_signed<V> || custom_unsigned<V> || custom_float<V> || custom_string<V> || custom_array<V> || custom_object<V>
    ) {
        auto assign = [&](std::optional<V> result) -> result_t<> {
            if (!result) return custom_error("custom deserializer rejected value");
            target = std::move(*result);
            return {};
        };
        if constexpr (custom_boolean<V>) {
            bool value{};
            if (auto status = read_value(value, input, opts, formatter); !status) return status;
            return assign(serializer<V>::from_boolean(value));
        } else if constexpr (custom_signed<V>) {
            using N = serializer_argument_t<decltype(&serializer<V>::from_signed)>;
            N value{};
            if (auto status = read_value(value, input, opts, formatter); !status) return status;
            return assign(serializer<V>::from_signed(value));
        } else if constexpr (custom_unsigned<V>) {
            using N = serializer_argument_t<decltype(&serializer<V>::from_unsigned)>;
            N value{};
            if (auto status = read_value(value, input, opts, formatter); !status) return status;
            return assign(serializer<V>::from_unsigned(value));
        } else if constexpr (custom_float<V>) {
            using N = serializer_argument_t<decltype(&serializer<V>::from_float)>;
            N value{};
            if (auto status = read_value(value, input, opts, formatter); !status) return status;
            return assign(serializer<V>::from_float(value));
        } else if constexpr (custom_string<V>) {
            std::string value{};
            if (auto status = read_value(value, input, opts, formatter); !status) return status;
            return assign(serializer<V>::from_string(value));
        } else if constexpr (custom_array<V>) {
            std::remove_cvref_t<decltype(serializer<V>::to_array(target))> value{};
            if (auto status = read_value(value, input, opts, formatter); !status) return status;
            return assign(serializer<V>::from_array(value));
        } else {
            std::remove_cvref_t<decltype(serializer<V>::to_object(target))> value{};
            if (auto status = read_value(value, input, opts, formatter); !status) return status;
            return assign(serializer<V>::from_object(value));
        }
    } else if constexpr (custom_number<V>) {
        simdjson::ondemand::json_type type{};
        if (auto error = input.type().get(type)) return json_error(error);
        if (type != simdjson::ondemand::json_type::number) return type_error("expected JSON number");
        std::string_view text{};
        if (auto error = input.raw_json().get(text)) return json_error(error);
        if (!valid_number_token(text)) return invalid_error("invalid JSON number");
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t' || text.back() == '\r' || text.back() == '\n')) text.remove_suffix(1);
        std::optional<V> result = serializer<V>::from_any_number(text);
        if (!result) return custom_error("custom deserializer rejected value");
        target = std::move(*result);
        return {};
    } else if constexpr (std::is_enum_v<V>) {
        simdjson::ondemand::json_type type{};
        if (auto error = input.type().get(type)) return json_error(error);
        if (type == simdjson::ondemand::json_type::string) {
            std::string_view text;
            if (auto error = input.get_string().get(text)) return json_error(error);
            auto value = enum_detail::from_name<V>(text, opts.enum_cast_case_sensitive);
            if (!value) return invalid_error("invalid enum name");
            target = *value;
            return {};
        }
        std::underlying_type_t<V> number{};
        if (auto result = read_integer(number, input); !result) return result;
        target = static_cast<V>(number);
        return {};
    } else if constexpr (reflection::detail::adapters::valarray_traits<V>::value) {
        simdjson::ondemand::array array;
        if (auto error = input.get_array().get(array)) return json_error(error);
        std::size_t count{};
        if (auto error = array.count_elements().get(count)) return json_error(error);
        V candidate{};
        candidate.resize(count);
        std::size_t index{};
        for (auto item_result : array) {
            simdjson::ondemand::value item;
            if (auto error = std::move(item_result).get(item)) return json_error(error);
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- count_elements() sized the candidate.
            if (auto status = read_value(candidate[index], item, opts, formatter); !status)
                return std::unexpected(reflection::detail::at_index(std::move(status.error()), index));
            ++index;
        }
        target = std::move(candidate);
        return {};
    } else if constexpr (sequence_traits<V>::value || vector_bool_traits<V>::value || tuple_traits<V>::value) {
        simdjson::ondemand::array array;
        if (auto error = input.get_array().get(array)) return json_error(error);
        V           candidate = target;
        std::size_t index     = 0;
        for (auto item_result : array) {
            simdjson::ondemand::value item;
            if (auto error = std::move(item_result).get(item)) return json_error(error);
            result_t<> status;
            if constexpr (vector_bool_traits<V>::value) {
                bool value{};
                status = read_value(value, item, opts, formatter);
                if (status) {
                    if (index < candidate.size()) candidate[index] = value; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                    else candidate.push_back(value);
                }
            } else if constexpr (sequence_traits<V>::value) {
                if constexpr (sequence_traits<V>::dynamic) {
                    if (index == candidate.size()) candidate.emplace_back();
                } else if (index == candidate.size()) {
                    return type_error("array is too long");
                }
                // The candidate was grown above, or its fixed size was checked.
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                status = read_value(candidate[index], item, opts, formatter);
            } else {
                if (index >= std::tuple_size_v<V>) return type_error("array is too long");
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    ((index == I ? static_cast<void>(status = read_value(std::get<I>(candidate), item, opts, formatter)) : void()), ...);
                }(std::make_index_sequence<std::tuple_size_v<V>>{});
            }
            if (!status) return std::unexpected(reflection::detail::at_index(std::move(status.error()), index));
            ++index;
        }
        if constexpr (vector_bool_traits<V>::value || (sequence_traits<V>::value && requires { candidate.resize(index); })) {
            candidate.resize(index);
        } else if constexpr (sequence_traits<V>::value) {
            if (index != candidate.size()) return type_error("array is too short");
        } else if constexpr (tuple_traits<V>::value) {
            if (index != std::tuple_size_v<V>) return type_error("array is too short");
        }
        target = std::move(candidate);
        return {};
    } else if constexpr (mutable_sequence<V>) {
        simdjson::ondemand::array array;
        if (auto error = input.get_array().get(array)) return json_error(error);
        V           candidate = empty_like(target);
        auto        cursor    = sequence_cursor(candidate);
        std::size_t index{};
        for (auto item_result : array) {
            simdjson::ondemand::value item;
            if (auto error = std::move(item_result).get(item)) return json_error(error);
            typename V::value_type value{};
            if (auto status = read_value(value, item, opts, formatter); !status)
                return std::unexpected(reflection::detail::at_index(std::move(status.error()), index));
            append_sequence(candidate, cursor, std::move(value));
            ++index;
        }
        target = std::move(candidate);
        return {};
    } else if constexpr (map_traits<V>::value || associative<V>) {
        simdjson::ondemand::object object;
        if (auto error = input.get_object().get(object)) return json_error(error);
        V                               result = empty_like(target);
        std::unordered_set<std::string> names;
        for (auto field_result : object) {
            simdjson::ondemand::field field;
            if (auto error = std::move(field_result).get(field)) return json_error(error);
            std::string_view key;
            if (auto error = field.unescaped_key().get(key)) return json_error(error);
            if (!names.emplace(key).second) {
                return std::unexpected(reflection::detail::at_path(error_info{error_code::duplicate_key, "duplicate map key"}, key));
            }
            bool is_null{};
            if (auto error = field.value().is_null().get(is_null)) return json_error(error);
            if (is_null && !variant_traits<typename V::mapped_type>::has_monostate) continue;
            if constexpr (map_traits<V>::value) {
                auto [position, inserted] = result.try_emplace(std::string(key));
                if (!inserted) {
                    return std::unexpected(reflection::detail::at_path(error_info{error_code::duplicate_key, "duplicate map key"}, key));
                }
                if (auto status = read_value(position->second, field.value(), opts, formatter); !status)
                    return std::unexpected(reflection::detail::at_path(std::move(status.error()), key));
            } else {
                auto converted = string_to_key<typename V::key_type>(key, opts.enum_cast_case_sensitive);
                if (!converted) {
                    error_code code = error_code::invalid_value;
                    if constexpr (std::is_arithmetic_v<typename V::key_type> && !std::same_as<typename V::key_type, bool>) {
                        auto parsed = string_utils::detail::parse_number<typename V::key_type>(key);
                        if (!parsed) code = parsed.error();
                    }
                    return std::unexpected(reflection::detail::at_path(error_info{code, "invalid map key: " + std::string(key)}, key));
                }
                auto [position, inserted] = [&] {
                    if constexpr (requires { result.try_emplace(std::move(*converted)); }) return result.try_emplace(std::move(*converted));
                    else return result.emplace(std::move(*converted), typename V::mapped_type{});
                }();
                if (!inserted) {
                    return std::unexpected(reflection::detail::at_path(error_info{error_code::duplicate_key, "duplicate map key"}, key));
                }
                if (auto status = read_value(position->second, field.value(), opts, formatter); !status)
                    return std::unexpected(reflection::detail::at_path(std::move(status.error()), key));
            }
        }
        target = std::move(result);
        return {};
    } else if constexpr (string_convertible<V>) {
        std::string value{};
        if (auto status = read_value(value, input, opts, formatter); !status) return status;
        target = std::move(value);
        return {};
    } else if constexpr (std::is_aggregate_v<V> && std::is_class_v<V>) {
        simdjson::ondemand::object object;
        if (auto error = input.get_object().get(object)) return json_error(error);
        auto                    fields = aggregate::fields(target);
        constexpr auto          count  = aggregate::count<V>();
        std::array<bool, count> seen{};
        static_assert(unique_field_names<V>(std::make_index_sequence<count>{}), "JSON reflection fields must have distinct names");
        auto names = reflection::detail::adapters::formatted_field_names<V>(formatter, std::make_index_sequence<count>{});
        if (!names) return std::unexpected(error_info{error_code::duplicate_key, names.error()});
        result_t<>                      errors;
        std::vector<std::string>        unknown_fields;
        std::unordered_set<std::string> input_fields;
        for (auto field_result : object) {
            simdjson::ondemand::field field;
            if (auto error = std::move(field_result).get(field)) return json_error(error);
            std::string_view key;
            if (auto error = field.unescaped_key().get(key)) return json_error(error);
            if (!input_fields.emplace(key).second) {
                reflection::detail::adapters::append_error(
                    errors,
                    reflection::detail::at_path(error_info{error_code::duplicate_key, "duplicate object field: " + std::string(key)}, key)
                );
            }
            bool       matched = false;
            result_t<> status;
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                ((key == std::get<I>(*names) ? static_cast<void>(
                                                   matched           = true,
                                                   std::get<I>(seen) = true,
                                                   read_object_field<I>(fields, field, std::get<I>(seen), status, opts, formatter)
                                               )
                                             : void()),
                 ...);
            }(std::make_index_sequence<count>{});
            if (!matched) {
                if (auto result = validate_ignored(field.value()); !result) return result;
                if (opts.check_unknown_fields) unknown_fields.emplace_back(key);
            }
            if (!status) { reflection::detail::adapters::append_error(errors, reflection::detail::at_path(std::move(status.error()), key)); }
        }
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (check_missing_field<I>(fields, *names, std::get<I>(seen), errors, opts), ...);
        }(std::make_index_sequence<count>{});
        for (const auto& key : unknown_fields) {
            reflection::detail::adapters::append_error(
                errors,
                reflection::detail::at_path(error_info{error_code::unknown_field, "unknown object field: " + key}, key)
            );
        }
        return errors;
    } else {
        static_assert(!sizeof(V), "This type is not supported by JSON reflection");
    }
}

} // namespace sculk::reflection::json::detail
