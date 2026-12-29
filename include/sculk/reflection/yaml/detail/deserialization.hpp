// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"
#include "sculk/reflection/utils/string_utils.hpp"
#include "sculk/reflection/yaml/detail/common.hpp"

namespace sculk::reflection::yaml::detail {

inline std::expected<std::string_view, std::string> alias_inline_comment(fy_node* node, std::string_view input) {
    auto*       token = fy_node_get_start_token(node);
    const auto* mark  = token ? fy_token_end_mark(token) : nullptr;
    if (!mark || mark->input_pos > input.size()) return std::unexpected("cannot locate YAML alias");
    auto line = input.substr(mark->input_pos);
    line      = line.substr(0, line.find_first_of("\r\n"));
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
    if (line.empty() || line.front() != '#') return std::string_view{};
    line.remove_prefix(1);
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) line.remove_prefix(1);
    return line;
}

inline std::expected<void, std::string> preserve_alias_comments(fy_node* node, std::string_view input, bool unresolved = false) {
    if (!node || fy_node_is_alias(node)) return {};
    void* iter = nullptr;
    if (fy_node_get_type(node) == FYNT_SEQUENCE) {
        while (auto* item = fy_node_sequence_iterate(node, &iter)) {
            if (unresolved && fy_node_is_alias(item)) {
                auto line = alias_inline_comment(item, input);
                if (!line) return std::unexpected(line.error());
                void*       next   = iter;
                const char* bottom = node_comment(node, fycp_bottom);
                if (!line->empty() && !fy_node_sequence_iterate(node, &next) && (!bottom || *line != bottom)) {
                    auto*       token = fy_node_get_start_token(item);
                    std::string comments;
                    if (const char* top = node_comment(item, fycp_top)) {
                        comments  = top;
                        comments += '\n';
                    }
                    comments += *line;
                    if (!token || fy_token_set_comment(token, fycp_top, comments.data(), comments.size()))
                        return std::unexpected("cannot preserve YAML alias comment");
                }
            } else if (auto result = preserve_alias_comments(item, input, unresolved); !result) return result;
        }
    } else if (fy_node_get_type(node) == FYNT_MAPPING) {
        while (auto* pair = fy_node_mapping_iterate(node, &iter)) {
            auto* child = fy_node_pair_value(pair);
            if (fy_node_is_alias(child)) {
                auto result = alias_inline_comment(child, input);
                if (!result) return std::unexpected(result.error());
                auto line = *result;
                if (!line.empty()) {
                    if (unresolved) {
                        void*       next   = iter;
                        const char* bottom = node_comment(node, fycp_bottom);
                        if (fy_node_mapping_iterate(node, &next) || (bottom && line == bottom)) continue;
                    }
                    auto* key    = fy_node_pair_key(pair);
                    bool  exists = false;
                    for (auto placement : {fycp_top, fycp_right, fycp_bottom})
                        if (const char* comment = node_comment(key, placement))
                            if (line == comment) exists = true;
                    if (!exists) {
                        std::string comments;
                        if (const char* previous = node_comment(key, fycp_top)) {
                            comments  = previous;
                            comments += '\n';
                        }
                        comments    += line;
                        auto* token  = fy_node_get_start_token(key);
                        if (!token || fy_token_set_comment(token, fycp_top, comments.data(), comments.size()))
                            return std::unexpected("cannot preserve YAML alias comment");
                    }
                }
            } else if (auto result = preserve_alias_comments(child, input, unresolved); !result) return result;
        }
    }
    return {};
}

template <typename T>
result_t<T> parse_number(std::string_view text) {
    const error_info invalid{error_code::invalid_value, "invalid YAML number"};
    const error_info range{error_code::value_out_of_range, "YAML number is out of range"};
    std::string      normalized;
    if (text.find('_') != std::string_view::npos) {
        auto digits = text;
        if (!digits.empty() && (digits.front() == '+' || digits.front() == '-')) digits.remove_prefix(1);
        const bool hexadecimal = std::is_integral_v<T> && digits.starts_with("0x");
        auto is_digit = [](char ch, bool hex) { return (ch >= '0' && ch <= '9') || (hex && ((ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'))); };
        normalized.reserve(text.size());
        for (std::size_t i = 0; i < text.size(); ++i) {
            // The loop bounds i and the condition below checks neighboring positions.
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            if (text[i] != '_') normalized.push_back(text[i]);
            else if (i == 0 || i + 1 == text.size() || !is_digit(text[i - 1], hexadecimal) || !is_digit(text[i + 1], hexadecimal))
                return std::unexpected(invalid);
            // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        }
        text = normalized;
    }
    if constexpr (std::is_integral_v<T>) {
        bool negative = false;
        if (!text.empty() && (text.front() == '+' || text.front() == '-')) {
            negative = text.front() == '-';
            text.remove_prefix(1);
        }
        int base = 10;
        if (text.starts_with("0x")) {
            base = 16;
            text.remove_prefix(2);
        } else if (text.starts_with("0o")) {
            base = 8;
            text.remove_prefix(2);
        } else if (text.starts_with("0b")) {
            base = 2;
            text.remove_prefix(2);
        }
        if (text.empty()) return std::unexpected(invalid);
        std::uintmax_t magnitude{};
        // The size offset denotes the end of the nonempty string view.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), magnitude, base);
        if (ec == std::errc::result_out_of_range) return std::unexpected(range);
        if (ec != std::errc{} || end != text.data() + text.size()) return std::unexpected(invalid);
        // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        if constexpr (std::is_signed_v<T>) {
            const auto max = static_cast<std::uintmax_t>(std::numeric_limits<T>::max());
            if (negative) {
                if (magnitude > max + 1) return std::unexpected(range);
                if (magnitude == max + 1) return std::numeric_limits<T>::min();
                return static_cast<T>(-static_cast<std::intmax_t>(magnitude));
            }
            if (magnitude > max) return std::unexpected(range);
        } else if (negative || magnitude > std::numeric_limits<T>::max()) return std::unexpected(range);
        return static_cast<T>(magnitude);
    } else {
        if (text == ".inf" || text == ".Inf" || text == ".INF" || text == "+.inf" || text == "+.Inf" || text == "+.INF")
            return std::numeric_limits<T>::infinity();
        if (text == "-.inf" || text == "-.Inf" || text == "-.INF") return -std::numeric_limits<T>::infinity();
        if (text == ".nan" || text == ".NaN" || text == ".NAN") return std::numeric_limits<T>::quiet_NaN();
        if (!text.empty() && text.front() == '+') text.remove_prefix(1);
        auto valid_decimal = [](std::string_view number) {
            std::size_t position{};
            if (position < number.size() && number.at(position) == '-') ++position;
            const auto integer_start = position;
            while (position < number.size() && number.at(position) >= '0' && number.at(position) <= '9') ++position;
            const bool has_integer  = position != integer_start;
            bool       has_fraction = false;
            if (position < number.size() && number.at(position) == '.') {
                ++position;
                const auto fraction_start = position;
                while (position < number.size() && number.at(position) >= '0' && number.at(position) <= '9') ++position;
                has_fraction = position != fraction_start;
            }
            if (!has_integer && !has_fraction) return false;
            if (position < number.size() && (number.at(position) == 'e' || number.at(position) == 'E')) {
                ++position;
                if (position < number.size() && (number.at(position) == '+' || number.at(position) == '-')) ++position;
                const auto exponent_start = position;
                while (position < number.size() && number.at(position) >= '0' && number.at(position) <= '9') ++position;
                if (position == exponent_start) return false;
            }
            return position == number.size();
        };
        if (text.empty() || !valid_decimal(text)) return std::unexpected(invalid);
        auto value = string_utils::detail::parse_number<T>(text);
        if (!value)
            return std::unexpected(
                error_info{value.error(), value.error() == error_code::invalid_value ? "invalid YAML number" : "YAML number is out of range"}
            );
        if (!std::isfinite(*value)) return std::unexpected(range);
        return *value;
    }
}

template <typename T>
consteval bool numeric_variant_alternative() {
    using V = std::remove_cvref_t<T>;
    if constexpr (has_custom<V> && extended::representation<serializer, V>().first == extended::conversion_kind::any_number) return true;
    else if constexpr (has_custom<V>) return numeric_variant_alternative<extended::representation_t<serializer, V>>();
    else if constexpr (traits::optional_traits<V>::value) return numeric_variant_alternative<typename V::value_type>();
    else if constexpr (
        traits::renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value
        || tagged_traits<V>::value
    )
        return numeric_variant_alternative<decltype(std::declval<V&>().storage())>();
    else return std::is_arithmetic_v<V>;
}

template <typename T>
consteval bool string_variant_alternative() {
    using V = std::remove_cvref_t<T>;
    if constexpr (has_custom<V> && extended::representation<serializer, V>().first == extended::conversion_kind::any_number) return false;
    else if constexpr (has_custom<V>) return string_variant_alternative<extended::representation_t<serializer, V>>();
    else if constexpr (traits::optional_traits<V>::value) return string_variant_alternative<typename V::value_type>();
    else if constexpr (traits::renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value || tagged_traits<V>::value)
        return string_variant_alternative<decltype(std::declval<V&>().storage())>();
    else return std::same_as<V, std::string>;
}

template <typename T>
consteval bool null_variant_alternative() {
    using V = std::remove_cvref_t<T>;
    if constexpr (has_custom<V>) return false;
    else if constexpr (traits::renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value || tagged_traits<V>::value)
        return null_variant_alternative<decltype(std::declval<V&>().storage())>();
    else return traits::optional_traits<V>::value || std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>;
}

template <typename T>
void read_key_comments(T& value, fy_node* key, fy_node* child, fy_node* inherited, fy_node* mapping_end, bool parent_comment, bool ignore_comments) {
    using V = std::remove_cvref_t<T>;
    if constexpr (traits::renamed_traits<V>::value || tagged_traits<V>::value)
        read_key_comments(value.storage(), key, child, inherited, mapping_end, parent_comment, ignore_comments);
    else if constexpr (annotated_traits<V>::value) {
        std::vector<std::string> comments;
        if (!ignore_comments) {
            if (inherited && parent_comment) {
                if (const char* comment = node_comment(inherited, fycp_right)) comments.emplace_back(comment);
            } else if (inherited) {
                for (auto placement : {fycp_top, fycp_right, fycp_bottom})
                    if (const char* comment = node_comment(inherited, placement)) comments.emplace_back(comment);
            }
            for (auto* node : {key, child})
                for (auto placement : {fycp_top, fycp_right, fycp_bottom})
                    if (const char* comment = node_comment(node, placement)) comments.emplace_back(comment);
            auto* end = mapping_end ? fy_node_get_end_token(mapping_end) : nullptr;
            if (end)
                if (const char* comment = fy_token_get_comment(end, fycp_top)) comments.emplace_back(comment);
        }
        value.set_comments(comments);
    }
}

template <typename T, typename F>
result_t<>
read(T& value, fy_node* node, const deserialization_options& opts, F& formatter, bool item_comment_consumed = false, bool tag_consumed = false) {
    using V = std::remove_cvref_t<T>;
    if (!node) return std::unexpected(error_info{error_code::invalid_value, "missing YAML node"});
    if (fy_node_is_alias(node)) return std::unexpected(error_info{error_code::invalid_value, "YAML aliases are not supported"});
    const auto tag = node_tag(node);
    if constexpr (!(traits::renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value
                    || traits::optional_traits<V>::value || tagged_traits<V>::value || traits::variant_traits<V>::value || has_custom<V>)) {
        if (!tag_consumed && !tag.empty() && tag != "!") {
            bool compatible = false;
            if constexpr (std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>) compatible = tag == "tag:yaml.org,2002:null";
            else if constexpr (std::same_as<V, std::string> || extended::string_convertible<V>) compatible = tag == "tag:yaml.org,2002:str";
            else if constexpr (std::same_as<V, bool>) compatible = tag == "tag:yaml.org,2002:bool";
            else if constexpr (std::is_integral_v<V>) compatible = tag == "tag:yaml.org,2002:int";
            else if constexpr (std::is_floating_point_v<V>) compatible = tag == "tag:yaml.org,2002:float" || tag == "tag:yaml.org,2002:int";
            else if constexpr (std::is_enum_v<V>) compatible = tag == "tag:yaml.org,2002:int" || tag == "tag:yaml.org,2002:str";
            else if constexpr (
                traits::sequence_traits<V>::value || traits::vector_bool_traits<V>::value || traits::tuple_traits<V>::value || extended::sequence<V>
            )
                compatible = tag == "tag:yaml.org,2002:seq";
            else if constexpr (extended::associative<V> || (std::is_aggregate_v<V> && std::is_class_v<V>))
                compatible = tag == "tag:yaml.org,2002:map";
            if (!compatible) return std::unexpected(error_info{error_code::type_mismatch, "YAML tag is incompatible with the destination type"});
        }
    }
    if constexpr (
        (traits::renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value
         || tagged_traits<V>::value)
        && !has_custom<V>
    ) {
        auto result = read(
            value.storage(),
            node,
            opts,
            formatter,
            item_comment_consumed || annotated_traits<V>::value,
            tag_consumed || tagged_traits<V>::value
        );
        if constexpr (tagged_traits<V>::value) {
            if (result) {
                if (tag.empty() || tag.starts_with('!')) value.tag.assign(tag);
                else value.tag = "!<" + std::string(tag) + ">";
            }
        }
        if constexpr (ranged_traits<V>::value)
            if (result) value.fix_range();
        if constexpr (dispatcher_traits<V>::value)
            if (result) value.call();
        if constexpr (annotated_traits<V>::value) {
            if (result) {
                std::vector<std::string> comments;
                if (!opts.ignore_comments)
                    for (auto placement : {fycp_top, fycp_right, fycp_bottom})
                        if (const char* comment = node_comment(node, placement)) comments.emplace_back(comment);
                value.set_comments(comments);
            }
        }
        return result;
    } else if constexpr (has_custom<V> && extended::representation<serializer, V>().first == extended::conversion_kind::any_number) {
        auto text = scalar(node);
        if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
        if (fy_node_get_style(node) != FYNS_PLAIN
            || (!tag_consumed && !tagged_traits<V>::value && !tag.empty() && tag != "!" && tag != "tag:yaml.org,2002:int"
                && tag != "tag:yaml.org,2002:float"))
            return std::unexpected(error_info{error_code::type_mismatch, "expected a YAML number"});
        if (!extended::valid_number(*text)) return std::unexpected(error_info{error_code::invalid_value, "invalid YAML number"});
        auto converted = serializer<V>::from_any_number(*text);
        if (!converted) return std::unexpected(error_info{error_code::conversion_error, "custom YAML conversion failed"});
        value = std::move(*converted);
        if constexpr (tagged_traits<V>::value) {
            if (tag.empty() || tag.starts_with('!')) value.tag.assign(tag);
            else value.tag = "!<" + std::string(tag) + ">";
        }
        if constexpr (annotated_traits<V>::value) read_key_comments(value, nullptr, node, nullptr, nullptr, false, opts.ignore_comments);
        return {};
    } else if constexpr (has_custom<V>) {
        using R = extended::representation_t<serializer, V>;
        R representation{};
        if (auto result = read(representation, node, opts, formatter, item_comment_consumed, tag_consumed || tagged_traits<V>::value); !result)
            return result;
        auto converted = extended::from_representation<serializer, V>(representation);
        if (!converted) return std::unexpected(error_info{error_code::conversion_error, "custom YAML conversion failed"});
        value = std::move(*converted);
        if constexpr (tagged_traits<V>::value) {
            if (tag.empty() || tag.starts_with('!')) value.tag.assign(tag);
            else value.tag = "!<" + std::string(tag) + ">";
        }
        if constexpr (annotated_traits<V>::value) read_key_comments(value, nullptr, node, nullptr, nullptr, false, opts.ignore_comments);
        return {};
    } else if constexpr (traits::optional_traits<V>::value) {
        if (fy_node_get_type(node) == FYNT_SCALAR) {
            auto text = scalar(node);
            if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
            if (is_null(node, *text)) {
                value.reset();
                return {};
            }
            if (tag == "tag:yaml.org,2002:null") return std::unexpected(error_info{error_code::invalid_value, "invalid explicit YAML null"});
        }
        auto candidate = value;
        if (!candidate) candidate.emplace();
        if (auto result = read(*candidate, node, opts, formatter, item_comment_consumed, tag_consumed); !result) return result;
        value = std::move(candidate);
        return {};
    } else if constexpr (traits::variant_traits<V>::value) {
        bool null_value    = false;
        bool string_scalar = false;
        enum class scalar_kind { other, boolean, integer, floating };
        scalar_kind kind = scalar_kind::other;
        if (fy_node_get_type(node) == FYNT_SCALAR) {
            auto text = scalar(node);
            if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
            null_value    = is_null(node, *text);
            string_scalar = tag == "tag:yaml.org,2002:str" || (tag.empty() && fy_node_get_style(node) != FYNS_PLAIN);
            if (!null_value && tag == "tag:yaml.org,2002:null")
                return std::unexpected(error_info{error_code::invalid_value, "invalid explicit YAML null"});
            if (!string_scalar) {
                const bool implicit = tag.empty() || tag.starts_with('!') || tag_consumed;
                if (tag == "tag:yaml.org,2002:bool"
                    || (implicit
                        && (*text == "true" || *text == "True" || *text == "TRUE" || *text == "false" || *text == "False" || *text == "FALSE")))
                    kind = scalar_kind::boolean;
                else if (tag == "tag:yaml.org,2002:int" || (implicit && (parse_number<std::intmax_t>(*text) || parse_number<std::uintmax_t>(*text))))
                    kind = scalar_kind::integer;
                else if (tag == "tag:yaml.org,2002:float" || (implicit && parse_number<double>(*text))) kind = scalar_kind::floating;
            }
        }
        if (null_value && traits::variant_traits<V>::has_monostate) {
            traits::set_monostate(value);
            return {};
        }
        result_t<> status  = std::unexpected(error_info{error_code::type_mismatch, "no variant alternative matched"});
        auto       attempt = [&]<std::size_t I>(bool strict) {
            using Alternative = std::variant_alternative_t<I, V>;
            if (status) return;
            if (null_value && !null_variant_alternative<Alternative>()) return;
            if (string_scalar && numeric_variant_alternative<Alternative>()) return;
            if (kind != scalar_kind::other && string_variant_alternative<Alternative>()) return;
            if (strict) {
                if constexpr (std::same_as<Alternative, bool>) {
                    if (kind != scalar_kind::boolean) return;
                } else if constexpr (std::is_integral_v<Alternative>) {
                    if (kind != scalar_kind::integer) return;
                } else if constexpr (std::is_floating_point_v<Alternative>) {
                    if (kind != scalar_kind::floating) return;
                } else return;
            }
            Alternative candidate{};
            if (read(candidate, node, opts, formatter, item_comment_consumed, tag_consumed)) {
                value.template emplace<I>(std::move(candidate));
                status = {};
            }
        };
        [&]<std::size_t... I>(std::index_sequence<I...>) {
            (attempt.template operator()<I>(true), ...);
            (attempt.template operator()<I>(false), ...);
        }(std::make_index_sequence<std::variant_size_v<V>>{});
        return status;
    } else if constexpr (std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>) {
        auto text = scalar(node);
        if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
        if (!is_null(node, *text)) return std::unexpected(error_info{error_code::type_mismatch, "expected YAML null"});
        if constexpr (std::same_as<V, std::nullptr_t>) value = nullptr;
        else value = {};
        return {};
    } else if constexpr (std::same_as<V, std::string>) {
        auto text = scalar(node);
        if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
        value.assign(*text);
        return {};
    } else if constexpr (std::same_as<V, bool>) {
        auto text = scalar(node);
        if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
        if (*text == "true" || *text == "True" || *text == "TRUE") value = true;
        else if (*text == "false" || *text == "False" || *text == "FALSE") value = false;
        else return std::unexpected(error_info{error_code::type_mismatch, "expected a YAML boolean"});
        return {};
    } else if constexpr (std::is_arithmetic_v<V>) {
        auto text = scalar(node);
        if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
        if constexpr (std::is_floating_point_v<V>) {
            auto digits = *text;
            if (!digits.empty() && (digits.front() == '+' || digits.front() == '-')) digits.remove_prefix(1);
            if (digits.starts_with("0x") || digits.starts_with("0o") || digits.starts_with("0b")) {
                auto signed_number = parse_number<std::intmax_t>(*text);
                if (signed_number) {
                    value = static_cast<V>(*signed_number);
                    return {};
                }
                auto unsigned_number = parse_number<std::uintmax_t>(*text);
                if (!unsigned_number) return std::unexpected(unsigned_number.error());
                value = static_cast<V>(*unsigned_number);
                return {};
            }
        }
        auto number = parse_number<V>(*text);
        if (!number) return std::unexpected(number.error());
        value = *number;
        return {};
    } else if constexpr (extended::string_convertible<V>) {
        std::string representation{};
        if (auto result = read(representation, node, opts, formatter, item_comment_consumed, tag_consumed); !result) return result;
        value = std::move(representation);
        return {};
    } else if constexpr (std::is_enum_v<V>) {
        auto text = scalar(node);
        if (!text) return std::unexpected(error_info{error_code::type_mismatch, text.error()});
        auto result = string_utils::str_to_enum<V, true>(*text, opts.enum_cast_case_sensitive);
        if (!result) return std::unexpected(error_info{error_code::invalid_value, "invalid YAML enum value"});
        value = *result;
        return {};
    } else if constexpr (extended::sequence<V>) {
        if (fy_node_get_type(node) != FYNT_SEQUENCE) return std::unexpected(error_info{error_code::type_mismatch, "expected a YAML sequence"});
        V           candidate = extended::empty_like(value);
        auto        cursor    = extended::sequence_cursor(candidate);
        void*       iter      = nullptr;
        auto        existing  = value.begin();
        std::size_t index{};
        while (auto* item = fy_node_sequence_iterate(node, &iter)) {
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
        if (fy_node_get_type(node) != FYNT_SEQUENCE) return std::unexpected(error_info{error_code::type_mismatch, "expected a YAML sequence"});
        V candidate{};
        candidate.resize(fy_node_sequence_item_count(node));
        void*       iter = nullptr;
        std::size_t index{};
        while (auto* item = fy_node_sequence_iterate(node, &iter)) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- the node item count sized the candidate.
            if (auto result = read(candidate[index], item, opts, formatter); !result)
                return std::unexpected(reflection::detail::at_index(std::move(result.error()), index));
            ++index;
        }
        value = std::move(candidate);
        return {};
    } else if constexpr (traits::sequence_traits<V>::value || traits::vector_bool_traits<V>::value || traits::tuple_traits<V>::value) {
        if (fy_node_get_type(node) != FYNT_SEQUENCE) return std::unexpected(error_info{error_code::type_mismatch, "expected a YAML sequence"});
        V           candidate = value;
        void*       iter      = nullptr;
        std::size_t index     = 0;
        while (auto* item = fy_node_sequence_iterate(node, &iter)) {
            result_t<> result;
            if constexpr (traits::vector_bool_traits<V>::value) {
                bool element{};
                result = read(element, item, opts, formatter);
                if (result) {
                    if (index < candidate.size()) candidate[index] = element; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                    else candidate.push_back(element);
                }
            } else if constexpr (traits::sequence_traits<V>::value) {
                if constexpr (traits::sequence_traits<V>::dynamic) {
                    if (index == candidate.size()) candidate.emplace_back();
                } else if (index >= candidate.size()) return std::unexpected(error_info{error_code::invalid_value, "YAML sequence is too long"});
                // The candidate was grown above, or its fixed size was checked.
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                result = read(candidate[index], item, opts, formatter);
            } else {
                if (index >= std::tuple_size_v<V>) return std::unexpected(error_info{error_code::invalid_value, "YAML sequence is too long"});
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    ((index == I ? static_cast<void>(result = read(std::get<I>(candidate), item, opts, formatter)) : void()), ...);
                }(std::make_index_sequence<std::tuple_size_v<V>>{});
            }
            if (!result) return std::unexpected(reflection::detail::at_index(std::move(result.error()), index));
            ++index;
        }
        if constexpr (traits::vector_bool_traits<V>::value || (traits::sequence_traits<V>::value && requires { candidate.resize(index); }))
            candidate.resize(index);
        else if constexpr (traits::sequence_traits<V>::value) {
            if (index != candidate.size()) return std::unexpected(error_info{error_code::invalid_value, "YAML sequence is too short"});
        } else if (index != std::tuple_size_v<V>) return std::unexpected(error_info{error_code::invalid_value, "YAML sequence is too short"});
        value = std::move(candidate);
        return {};
    } else if constexpr (extended::associative<V> || (std::is_aggregate_v<V> && std::is_class_v<V>)) {
        if (fy_node_get_type(node) != FYNT_MAPPING) return std::unexpected(error_info{error_code::type_mismatch, "expected a YAML mapping"});
        std::unordered_set<std::string> seen;
        std::unordered_set<std::string> present;
        void*                           iter  = nullptr;
        bool                            first = true;
        auto                            names = [&] {
            if constexpr (extended::associative<V>) return result_t<std::array<std::string, 0>>(std::array<std::string, 0>{});
            else {
                constexpr auto count  = aggregate::count<V>();
                auto           result = traits::formatted_field_names<V>(formatter, std::make_index_sequence<count>{});
                if (!result) return result_t<std::array<std::string, count>>(std::unexpected(error_info{error_code::invalid_value, result.error()}));
                return result_t<std::array<std::string, count>>(*result);
            }
        }();
        if (!names) return std::unexpected(names.error());
        std::optional<V> staged{};
        if constexpr (extended::associative<V>) { staged.emplace(extended::empty_like(value)); }
        std::vector<fy_node*> raw_keys;
        result_t<>            errors;
        while (auto* pair = fy_node_mapping_iterate(node, &iter)) {
            const bool first_pair   = first;
            first                   = false;
            void*      next_iter    = iter;
            const bool last_pair    = !fy_node_mapping_iterate(node, &next_iter);
            auto*      key          = fy_node_pair_key(pair);
            auto*      child        = fy_node_pair_value(pair);
            bool       null_value   = false;
            bool       invalid_null = false;
            if (child && fy_node_get_type(child) == FYNT_SCALAR) {
                auto text = scalar(child);
                if (!text) return std::unexpected(error_info{error_code::invalid_value, text.error()});
                null_value   = is_null(child, *text);
                invalid_null = !null_value && node_tag(child) == "tag:yaml.org,2002:null";
            }
            if constexpr (extended::associative<V>) {
                for (auto* previous : raw_keys)
                    if (same_key(previous, key)) return std::unexpected(error_info{error_code::duplicate_key, "duplicate YAML mapping key"});
                raw_keys.push_back(key);
                using Key      = typename V::key_type;
                auto converted = [&]() -> result_t<Key> {
                    if constexpr (has_custom<Key>) {
                        using Representation = extended::representation_t<serializer, Key>;
                        Representation representation{};
                        if (auto result = read(representation, key, opts, formatter); !result) return std::unexpected(result.error());
                        auto value = extended::from_representation<serializer, Key>(representation);
                        if (!value) return std::unexpected(error_info{error_code::conversion_error, "custom YAML key conversion failed"});
                        return std::move(*value);
                    } else if constexpr (extended::string_convertible<Key>) {
                        std::string representation;
                        if (auto result = read(representation, key, opts, formatter); !result) return std::unexpected(result.error());
                        if constexpr (std::is_constructible_v<Key, std::string>) return Key(std::move(representation));
                        else {
                            Key value{};
                            value = std::move(representation);
                            return value;
                        }
                    } else if constexpr (std::default_initializable<Key>) {
                        Key value{};
                        if (auto result = read(value, key, opts, formatter); !result) return std::unexpected(result.error());
                        return value;
                    } else
                        return std::unexpected(
                            error_info{error_code::unsupported_type, "YAML mapping key type is not default constructible or custom-convertible"}
                        );
                }();
                auto              key_name = scalar(key);
                const std::string key_path = key_name ? std::string(*key_name) : std::string{};
                if (!converted) return std::unexpected(reflection::detail::at_path(std::move(converted.error()), key_path));
                if (invalid_null)
                    return std::unexpected(
                        reflection::detail::at_path(error_info{error_code::invalid_value, "invalid explicit YAML null"}, key_path)
                    );
                if (null_value && !has_custom<typename V::mapped_type> && !traits::variant_traits<typename V::mapped_type>::has_monostate) continue;
                auto [it, inserted] = staged->emplace(std::move(*converted), typename V::mapped_type{});
                if (!inserted)
                    return std::unexpected(
                        reflection::detail::at_path(error_info{error_code::duplicate_key, "duplicate converted YAML mapping key"}, key_path)
                    );
                if (auto result = read(it->second, child, opts, formatter); !result)
                    return std::unexpected(reflection::detail::at_path(std::move(result.error()), key_path));
                read_key_comments(it->second, key, child, nullptr, last_pair ? node : nullptr, false, opts.ignore_comments);
            } else {
                const auto key_tag = node_tag(key);
                if (!key_tag.empty() && key_tag != "!" && key_tag != "tag:yaml.org,2002:str")
                    return std::unexpected(error_info{error_code::type_mismatch, "YAML aggregate field name must be a string"});
                auto name = scalar(key);
                if (!name) return std::unexpected(error_info{error_code::type_mismatch, name.error()});
                if (!seen.emplace(*name).second)
                    return std::unexpected(reflection::detail::at_path(error_info{error_code::duplicate_key, "duplicate YAML mapping key"}, *name));
                constexpr auto count = aggregate::count<V>();
                static_assert(traits::unique_field_names<V>(std::make_index_sequence<count>{}), "YAML fields must have distinct names");
                auto       fields  = aggregate::fields(value);
                bool       matched = false;
                result_t<> result;
                [&]<std::size_t... I>(std::index_sequence<I...>) {
                    (
                        [&] {
                            if (*name != std::get<I>(*names)) return;
                            matched     = true;
                            auto& field = *aggregate::pointer_at<I>(fields);
                            using Field = std::remove_cvref_t<decltype(field)>;
                            if (!null_value || accepts_absent<decltype(field)>() || has_custom<Field>) present.emplace(*name);
                            if (invalid_null) result = std::unexpected(error_info{error_code::invalid_value, "invalid explicit YAML null"});
                            else if (null_value) {
                                if constexpr (has_custom<Field>) result = read(field, child, opts, formatter);
                                else reset_absent(field);
                            } else result = read(field, child, opts, formatter);
                            auto* parent = fy_node_get_parent(node);
                            auto* inherited =
                                first_pair && !item_comment_consumed && parent && fy_node_get_type(parent) == FYNT_SEQUENCE ? node : nullptr;
                            bool parent_comment = false;
                            if (inherited && !node_comment(inherited, fycp_top)) {
                                void* parent_iter = nullptr;
                                if (fy_node_sequence_iterate(parent, &parent_iter) == node && node_comment(parent, fycp_right)) {
                                    inherited      = parent;
                                    parent_comment = true;
                                }
                            }
                            if (result)
                                read_key_comments(
                                    field,
                                    fy_node_pair_key(pair),
                                    child,
                                    inherited,
                                    last_pair ? node : nullptr,
                                    parent_comment,
                                    opts.ignore_comments
                                );
                        }(),
                        ...);
                }(std::make_index_sequence<count>{});
                if (!matched && opts.check_unknown_fields)
                    traits::append_error(errors, reflection::detail::at_path(error_info{error_code::unknown_field, "unknown YAML field"}, *name));
                if (!matched && invalid_null)
                    traits::append_error(
                        errors,
                        reflection::detail::at_path(error_info{error_code::invalid_value, "invalid explicit YAML null"}, *name)
                    );
                if (!result) traits::append_error(errors, reflection::detail::at_path(std::move(result.error()), *name));
            }
        }
        if constexpr (!extended::associative<V>) {
            constexpr auto count  = aggregate::count<V>();
            auto           fields = aggregate::fields(value);
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (([&] {
                     if (present.contains(std::get<I>(*names))) return;
                     if constexpr (accepts_absent<decltype(*aggregate::pointer_at<I>(fields))>()) reset_absent(*aggregate::pointer_at<I>(fields));
                     else if (opts.check_missing_fields)
                         traits::append_error(
                             errors,
                             reflection::detail::at_path(
                                 error_info{error_code::missing_field, "missing field: " + std::get<I>(*names)},
                                 std::get<I>(*names)
                             )
                         );
                 }()),
                 ...);
            }(std::make_index_sequence<count>{});
        } else value = std::move(*staged);
        return errors;
    } else {
        static_assert(!sizeof(V), "This type is not supported by YAML reflection");
    }
}

template <typename T, typename F>
[[nodiscard]] result_t<void> deserialize_document(T& value, std::string_view input, const deserialization_options& opts, F& formatter) {
    if (!valid_utf8(input)) return std::unexpected(error_info{error_code::invalid_value, "YAML input contains invalid UTF-8"});
    fy_parse_cfg config{};
    config.flags = static_cast<fy_parse_cfg_flags>(FYPCF_QUIET | FYPCF_PARSE_COMMENTS | FYPCF_KEEP_STYLE | FYPCF_ALLOW_DUPLICATE_KEYS);
    std::unique_ptr<fy_parser, decltype(&fy_parser_destroy)> parser(fy_parser_create(&config), fy_parser_destroy);
    if (!parser) return std::unexpected(error_info{error_code::parse_error, "cannot create YAML parser"});
    if (fy_parser_set_string(parser.get(), input.data(), input.size()))
        return std::unexpected(error_info{error_code::parse_error, "cannot set YAML input"});
    auto                                            destroy = [&](fy_document* document) { fy_parse_document_destroy(parser.get(), document); };
    std::unique_ptr<fy_document, decltype(destroy)> document(fy_parse_load_document(parser.get()), destroy);
    if (!document) return std::unexpected(error_info{error_code::parse_error, "invalid or empty YAML document"});
    if (auto keys = validate_mapping_keys(fy_document_root(document.get())); !keys)
        return std::unexpected(error_info{error_code::duplicate_key, keys.error()});
    if (!opts.ignore_comments)
        if (auto result = preserve_alias_comments(fy_document_root(document.get()), input); !result)
            return std::unexpected(error_info{error_code::comment_merge_error, result.error()});
    if (needs_document_resolution(fy_document_root(document.get())) && fy_document_resolve(document.get()))
        return std::unexpected(error_info{error_code::parse_error, "cannot resolve YAML aliases or merge keys"});
    if (auto result = read(value, fy_document_root(document.get()), opts, formatter); !result)
        return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    std::unique_ptr<fy_document, decltype(destroy)> extra(fy_parse_load_document(parser.get()), destroy);
    if (extra) return std::unexpected(error_info{error_code::parse_error, "multiple YAML documents are not supported"});
    if (fy_parser_get_stream_error(parser.get())) return std::unexpected(error_info{error_code::parse_error, "invalid trailing YAML content"});
    return {};
}


} // namespace sculk::reflection::yaml::detail
