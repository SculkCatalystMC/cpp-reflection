// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/annotated.hpp"
#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/detail/utf8.hpp"
#include "sculk/reflection/detail/yaml_toml_adapters.hpp"
#include "sculk/reflection/dispatcher.hpp"
#include "sculk/reflection/ranged.hpp"
#include "sculk/reflection/utils/string_utils.hpp"
#include "sculk/reflection/yaml/options.hpp"
#include "sculk/reflection/yaml/tagged.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <libfyaml.h>
#include <limits>
#include <memory>
#include <ranges>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sculk::reflection::yaml {

/// Specialize with matching to_/from_ functions for boolean, signed, unsigned,
/// float, string, object, array, any_number or value. The from_ function returns
/// optional<T>; object, array and value use supported C++ representation types.
/// Defining more than one conversion category is a compile-time error.
/// Custom conversion precedes wrappers; native scalar types keep their normal conversion.
/// String functions also customize mapping keys. Key collisions are errors.
/// any_number accepts JSON-style decimal syntax and preserves its text.
template <typename T>
struct serializer {};

} // namespace sculk::reflection::yaml

namespace sculk::reflection::yaml::detail {

using reflection::detail::valid_utf8;

namespace traits    = reflection::detail::adapters;
namespace extended  = reflection::detail::yaml_toml_adapters;
namespace aggregate = reflection::detail::aggregate::detail;

template <typename T>
struct annotated_traits : std::false_type {};
template <typename T, fixed_string... Comments>
struct annotated_traits<annotated<T, Comments...>> : std::true_type {};
template <typename T>
struct ranged_traits : std::false_type {};
template <typename T, fixed_number<T> Min, fixed_number<T> Max>
struct ranged_traits<ranged<T, Min, Max>> : std::true_type {};
template <typename T>
struct dispatcher_traits : std::false_type {};
template <typename T, concepts::is_dispatcher_listener<T> L, bool CallInit>
struct dispatcher_traits<dispatcher<T, L, CallInit>> : std::true_type {};
template <typename T>
struct tagged_traits : std::false_type {};
template <typename T>
struct tagged_traits<tagged<T>> : std::true_type {};

template <typename T>
inline constexpr bool has_custom = !std::is_arithmetic_v<T> && !std::same_as<T, std::string> && !std::same_as<T, std::nullptr_t>
                                && !std::same_as<T, std::monostate> && !std::same_as<extended::representation_t<serializer, T>, void>;

template <typename T>
consteval bool accepts_absent() {
    using V = std::remove_cvref_t<T>;
    if constexpr (has_custom<V>) return false;
    else if constexpr (traits::renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value || tagged_traits<V>::value)
        return accepts_absent<decltype(std::declval<V&>().storage())>();
    else return traits::optional_traits<V>::value || traits::variant_traits<V>::has_monostate;
}

template <typename T>
void reset_absent(T& value) {
    using V = std::remove_cvref_t<T>;
    if constexpr (traits::renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value || tagged_traits<V>::value)
        reset_absent(value.storage());
    else if constexpr (traits::optional_traits<V>::value) value.reset();
    else if constexpr (traits::variant_traits<V>::has_monostate) traits::set_monostate(value);
}

template <typename T>
bool is_null_field(const T& value) {
    using V = std::remove_cvref_t<T>;
    if constexpr (has_custom<V>) return false;
    else if constexpr (traits::renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value || tagged_traits<V>::value)
        return is_null_field(value.storage());
    else if constexpr (traits::optional_traits<V>::value) return !value || is_null_field(*value);
    else if constexpr (traits::variant_traits<V>::value)
        return !value.valueless_by_exception() && std::visit([](const auto& item) { return is_null_field(item); }, value);
    else return std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>;
}

using document_ptr = std::unique_ptr<fy_document, decltype(&fy_document_destroy)>;
using node_ptr     = std::unique_ptr<fy_node, decltype(&fy_node_free)>;

inline std::expected<std::string_view, std::string> scalar(fy_node* node) {
    if (!node || fy_node_get_type(node) != FYNT_SCALAR || fy_node_is_alias(node)) return std::unexpected("expected a YAML scalar");
    size_t      size{};
    const char* text = fy_node_get_scalar(node, &size);
    if (!text) return std::unexpected("cannot read YAML scalar");
    return std::string_view(text, size);
}

inline std::string_view node_tag(fy_node* node) {
    std::size_t length = 0;
    const char* text   = fy_node_get_tag(node, &length);
    return text ? std::string_view(text, length) : std::string_view{};
}

inline bool is_null(fy_node* node, std::string_view text) {
    const auto tag = node_tag(node);
    if (!tag.empty() && tag != "!" && tag != "tag:yaml.org,2002:null") return false;
    return (tag == "tag:yaml.org,2002:null" || fy_node_get_style(node) == FYNS_PLAIN)
        && (text.empty() || text == "~" || text == "null" || text == "Null" || text == "NULL");
}

inline const char* node_comment(fy_node* node, fy_comment_placement placement) {
    if (!node) return nullptr;
    if (const char* comment = fy_node_get_comment(node, placement)) return comment;
    auto* end = fy_node_get_end_token(node);
    return end ? fy_token_get_comment(end, placement) : nullptr;
}

inline bool implicitly_typed_scalar(std::string_view text) {
    if (text.empty() || text == "~" || text == "null" || text == "Null" || text == "NULL" || text == "true" || text == "True" || text == "TRUE"
        || text == "false" || text == "False" || text == "FALSE" || text == ".inf" || text == ".Inf" || text == ".INF" || text == "+.inf"
        || text == "+.Inf" || text == "+.INF" || text == "-.inf" || text == "-.Inf" || text == "-.INF" || text == ".nan" || text == ".NaN"
        || text == ".NAN")
        return true;
    if (text.starts_with("0x") || text.starts_with("0o") || text.starts_with("0b") || text.starts_with("-0x") || text.starts_with("-0o")
        || text.starts_with("-0b") || text.starts_with("+0x") || text.starts_with("+0o") || text.starts_with("+0b"))
        return true;
    if (text.find('_') != std::string_view::npos) {
        auto digits = text;
        if (digits.starts_with('+') || digits.starts_with('-')) digits.remove_prefix(1);
        if (!digits.empty() && ((digits.front() >= '0' && digits.front() <= '9') || digits.front() == '.')) return true;
    }
    auto numeric_text = text;
    if (numeric_text.starts_with('+')) numeric_text.remove_prefix(1);
    if (numeric_text.empty()) return false;
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-pointer-arithmetic) -- from_chars requires a bounded iterator pair.
    const auto*  end = numeric_text.data() + numeric_text.size();
    std::int64_t signed_value{};
    const auto [signed_end, signed_error] = std::from_chars(numeric_text.data(), end, signed_value);
    if (signed_error == std::errc{} && signed_end == end) return true;
    std::uint64_t unsigned_value{};
    const auto [unsigned_end, unsigned_error] = std::from_chars(numeric_text.data(), end, unsigned_value);
    if (unsigned_error == std::errc{} && unsigned_end == end) return true;
    double floating_value{};
    const auto [float_end, float_error] = std::from_chars(numeric_text.data(), end, floating_value);
    // NOLINTEND(cppcoreguidelines-pro-bounds-pointer-arithmetic)
    return float_error == std::errc{} && float_end == end;
}

inline constexpr std::string_view core_tag = "tag:yaml.org,2002:";

inline bool decimal_digits(std::string_view text) {
    return !text.empty() && std::ranges::all_of(text, [](char c) { return c >= '0' && c <= '9'; });
}

inline bool strip_sign(std::string_view& text) {
    const bool negative = text.starts_with('-');
    if (negative || text.starts_with('+')) text.remove_prefix(1);
    return negative;
}

inline std::string_view trim_zeroes(std::string_view text) {
    const auto first = text.find_first_not_of('0');
    return first == std::string_view::npos ? std::string_view("0") : text.substr(first);
}

inline int integer_base(std::string_view text) {
    if (text.starts_with("0o") && text.size() > 2 && text.substr(2).find_first_not_of("01234567") == std::string_view::npos) return 8;
    if (text.starts_with("0x") && text.size() > 2 && text.substr(2).find_first_not_of("0123456789abcdefABCDEF") == std::string_view::npos) return 16;
    strip_sign(text);
    return decimal_digits(text) ? 10 : 0;
}

inline std::string canonical_integer(std::string_view text, int base) {
    const bool negative = strip_sign(text);
    if (base == 10) {
        text = trim_zeroes(text);
        return negative && text != "0" ? "-" + std::string(text) : std::string(text);
    }
    // Keep digits in reverse order while converting so the magnitude is not limited by a C++ integer type.
    std::string digits("0");
    for (char c : trim_zeroes(text.substr(2))) {
        int carry = c <= '9' ? c - '0' : c <= 'F' ? c - 'A' + 10 : c - 'a' + 10;
        for (char& digit : digits) {
            carry += (digit - '0') * base;
            digit  = static_cast<char>('0' + carry % 10);
            carry /= 10;
        }
        for (; carry; carry /= 10) digits.push_back(static_cast<char>('0' + carry % 10));
    }
    std::ranges::reverse(digits);
    return digits;
}

struct decimal_float {
    std::string_view whole, fraction, exponent;
    bool             negative;
};

inline std::optional<decimal_float> split_decimal_float(std::string_view text) {
    const bool negative        = strip_sign(text);
    const auto e               = text.find_first_of("eE");
    auto       exponent        = e == std::string_view::npos ? std::string_view("0") : text.substr(e + 1);
    auto       exponent_digits = exponent;
    strip_sign(exponent_digits);
    if (!decimal_digits(exponent_digits)) return std::nullopt;
    auto       mantissa = text.substr(0, e);
    const auto dot      = mantissa.find('.');
    auto       whole    = mantissa.substr(0, dot);
    auto       fraction = dot == std::string_view::npos ? std::string_view{} : mantissa.substr(dot + 1);
    if ((whole.empty() && fraction.empty()) || (!whole.empty() && !decimal_digits(whole)) || (!fraction.empty() && !decimal_digits(fraction)))
        return std::nullopt;
    return decimal_float{whole, fraction, exponent, negative};
}

// Adjust the exponent as decimal digits so key equality never depends on floating-point rounding or range.
inline std::string canonical_exponent(std::string_view exponent, std::size_t offset, bool subtract) {
    bool negative               = strip_sign(exponent);
    exponent                    = trim_zeroes(exponent);
    const std::string delta     = std::to_string(offset);
    std::string_view  magnitude = delta;
    const bool        add       = negative == subtract;
    if (!add && (exponent.size() < magnitude.size() || (exponent.size() == magnitude.size() && exponent < magnitude))) {
        std::swap(exponent, magnitude);
        negative = subtract;
    }
    std::string result(exponent);
    auto        other = magnitude.rbegin();
    int         carry = 0;
    for (char& digit : result | std::views::reverse) {
        const int adjustment = other == magnitude.rend() ? 0 : *other++ - '0';
        int       sum        = digit - '0' + carry + (add ? adjustment : -adjustment);
        carry                = sum < 0 ? -1 : sum / 10;
        if (sum < 0) sum += 10;
        digit = static_cast<char>('0' + sum % 10);
    }
    if (add && other != magnitude.rend()) {
        for (; other != magnitude.rend(); ++other) {
            const int sum = *other - '0' + carry;
            result.insert(result.begin(), static_cast<char>('0' + sum % 10));
            carry = sum / 10;
        }
    }
    if (carry > 0) result.insert(result.begin(), '1');
    const auto normalized = trim_zeroes(result);
    return negative && normalized != "0" ? "-" + std::string(normalized) : std::string(normalized);
}

inline std::string canonical_float(const decimal_float& number) {
    std::string digits(number.whole);
    digits          += number.fraction;
    const auto last  = digits.find_last_not_of('0');
    if (last == std::string::npos) return "0";
    const auto trailing = digits.size() - last - 1;
    digits.resize(last + 1);
    const auto fraction = number.fraction.size();
    const auto exponent = canonical_exponent(number.exponent, trailing < fraction ? fraction - trailing : trailing - fraction, trailing < fraction);
    return (number.negative ? "-" : "") + std::string(trim_zeroes(digits)) + "e" + exponent;
}

inline std::string_view resolved_key_tag(fy_node* node, std::string_view text = {}) {
    const auto tag = node_tag(node);
    if (!tag.empty() && tag != "!") return tag;
    if (fy_node_get_type(node) == FYNT_MAPPING) return "tag:yaml.org,2002:map";
    if (fy_node_get_type(node) == FYNT_SEQUENCE) return "tag:yaml.org,2002:seq";
    if (tag == "!" || fy_node_get_style(node) != FYNS_PLAIN) return "tag:yaml.org,2002:str";
    if (is_null(node, text)) return "tag:yaml.org,2002:null";
    if (text == "true" || text == "True" || text == "TRUE" || text == "false" || text == "False" || text == "FALSE") return "tag:yaml.org,2002:bool";
    if (text.find_first_of("0123456789+-.") != 0) return "tag:yaml.org,2002:str";
    if (integer_base(text)) return "tag:yaml.org,2002:int";
    auto special = text;
    strip_sign(special);
    if (special == ".inf" || special == ".Inf" || special == ".INF" || text == ".nan" || text == ".NaN" || text == ".NAN"
        || split_decimal_float(text))
        return "tag:yaml.org,2002:float";
    return "tag:yaml.org,2002:str";
}

inline std::string canonical_key_scalar(std::string_view tag, std::string_view text) {
    if (!tag.starts_with(core_tag)) return std::string(text);
    tag.remove_prefix(core_tag.size());
    if (tag == "int") {
        if (const auto base = integer_base(text)) return canonical_integer(text, base);
    } else if (tag == "float") {
        if (auto number = split_decimal_float(text)) return canonical_float(*number);
        auto       special  = text;
        const bool negative = strip_sign(special);
        if (special == ".inf" || special == ".Inf" || special == ".INF") return negative ? "-.inf" : ".inf";
        if (text == ".nan" || text == ".NaN" || text == ".NAN") return ".nan";
    } else if (tag == "bool") {
        if (text == "True" || text == "TRUE") return "true";
        if (text == "False" || text == "FALSE") return "false";
    } else if (tag == "null" && (text.empty() || text == "~" || text == "Null" || text == "NULL")) return "null";
    return std::string(text);
}

inline bool same_tree(fy_node* left, fy_node* right, bool key = false) {
    if (!left || !right || fy_node_get_type(left) != fy_node_get_type(right)) return false;
    if (!key && node_tag(left) != node_tag(right)) return false;
    if (key && fy_node_get_type(left) != FYNT_SCALAR && resolved_key_tag(left) != resolved_key_tag(right)) return false;
    switch (fy_node_get_type(left)) {
    case FYNT_SCALAR: {
        auto a = scalar(left), b = scalar(right);
        if (!a || !b) return false;
        if (key) {
            const auto tag = resolved_key_tag(left, *a);
            if (tag != resolved_key_tag(right, *b)) return false;
            if (*a == *b) return true;
            if (tag != "tag:yaml.org,2002:int" && tag != "tag:yaml.org,2002:float" && tag != "tag:yaml.org,2002:bool"
                && tag != "tag:yaml.org,2002:null")
                return false;
            return canonical_key_scalar(tag, *a) == canonical_key_scalar(tag, *b);
        }
        if (*a != *b) return false;
        const bool left_plain  = fy_node_get_style(left) == FYNS_PLAIN;
        const bool right_plain = fy_node_get_style(right) == FYNS_PLAIN;
        const auto tag         = node_tag(left);
        return left_plain == right_plain || (!tag.empty() && tag != "!") || !implicitly_typed_scalar(*a);
    }
    case FYNT_SEQUENCE: {
        if (fy_node_sequence_item_count(left) != fy_node_sequence_item_count(right)) return false;
        void* a = nullptr;
        void* b = nullptr;
        while (auto* item = fy_node_sequence_iterate(left, &a))
            if (!same_tree(item, fy_node_sequence_iterate(right, &b), key)) return false;
        return true;
    }
    case FYNT_MAPPING: {
        if (fy_node_mapping_item_count(left) != fy_node_mapping_item_count(right)) return false;
        std::vector<fy_node_pair*> right_pairs;
        void*                      right_iter = nullptr;
        while (auto* pair = fy_node_mapping_iterate(right, &right_iter)) right_pairs.push_back(pair);
        void* left_iter = nullptr;
        while (auto* left_pair = fy_node_mapping_iterate(left, &left_iter)) {
            auto found = std::find_if(right_pairs.begin(), right_pairs.end(), [&](fy_node_pair* right_pair) {
                return same_tree(fy_node_pair_key(left_pair), fy_node_pair_key(right_pair), true)
                    && same_tree(fy_node_pair_value(left_pair), fy_node_pair_value(right_pair), key);
            });
            if (found == right_pairs.end()) return false;
            right_pairs.erase(found);
        }
        return true;
    }
    }
    return false;
}

inline bool same_key(fy_node* left, fy_node* right) { return same_tree(left, right, true); }

inline std::expected<void, std::string> validate_mapping_keys(fy_node* node) {
    if (!node) return std::unexpected("missing YAML node");
    void* iter = nullptr;
    if (fy_node_get_type(node) == FYNT_SEQUENCE) {
        while (auto* item = fy_node_sequence_iterate(node, &iter))
            if (auto result = validate_mapping_keys(item); !result) return result;
    } else if (fy_node_get_type(node) == FYNT_MAPPING) {
        std::vector<fy_node*> keys;
        while (auto* pair = fy_node_mapping_iterate(node, &iter)) {
            auto* key = fy_node_pair_key(pair);
            if (std::any_of(keys.begin(), keys.end(), [&](fy_node* previous) { return same_key(previous, key); }))
                return std::unexpected("duplicate YAML mapping key");
            keys.push_back(key);
            if (auto result = validate_mapping_keys(key); !result) return result;
            if (auto result = validate_mapping_keys(fy_node_pair_value(pair)); !result) return result;
        }
    }
    return {};
}

inline bool needs_document_resolution(fy_node* node) {
    if (!node) return false;
    if (fy_node_is_alias(node)) return true;
    void* iter = nullptr;
    if (fy_node_get_type(node) == FYNT_SEQUENCE) {
        while (auto* item = fy_node_sequence_iterate(node, &iter))
            if (needs_document_resolution(item)) return true;
    } else if (fy_node_get_type(node) == FYNT_MAPPING) {
        while (auto* pair = fy_node_mapping_iterate(node, &iter)) {
            auto*      key  = fy_node_pair_key(pair);
            auto       name = scalar(key);
            const auto tag  = node_tag(key);
            if (name && *name == "<<" && (tag.empty() || tag == "!" || tag == "tag:yaml.org,2002:merge")) return true;
            if (needs_document_resolution(key) || needs_document_resolution(fy_node_pair_value(pair))) return true;
        }
    }
    return false;
}

inline bool same_comments(fy_node* left, fy_node* right) {
    if (!left || !right) return false;
    for (auto placement : {fycp_top, fycp_right, fycp_bottom}) {
        const char* original = node_comment(left, placement);
        const char* emitted  = node_comment(right, placement);
        if (original && (!emitted || std::string_view(original) != emitted)) {
            bool matches_split = false;
            if (placement == fycp_right && emitted) {
                std::string_view text(original);
                const auto       split    = text.find('\n');
                auto*            parent   = fy_node_get_parent(right);
                auto*            end      = parent ? fy_node_get_end_token(parent) : nullptr;
                const char*      trailing = end ? fy_token_get_comment(end, fycp_top) : nullptr;
                matches_split = split != std::string_view::npos && text.substr(0, split) == emitted && trailing && text.substr(split + 1) == trailing;
            }
            if (!matches_split) return false;
        }
    }
    if (fy_node_get_type(left) == FYNT_SEQUENCE) {
        void* a = nullptr;
        void* b = nullptr;
        while (auto* item = fy_node_sequence_iterate(left, &a))
            if (!same_comments(item, fy_node_sequence_iterate(right, &b))) return false;
    } else if (fy_node_get_type(left) == FYNT_MAPPING) {
        std::vector<fy_node_pair*> right_pairs;
        void*                      right_iter = nullptr;
        while (auto* pair = fy_node_mapping_iterate(right, &right_iter)) right_pairs.push_back(pair);
        void* left_iter = nullptr;
        bool  first     = true;
        while (auto* pair = fy_node_mapping_iterate(left, &left_iter)) {
            auto found = std::find_if(right_pairs.begin(), right_pairs.end(), [&](fy_node_pair* candidate) {
                if (!same_key(fy_node_pair_key(pair), fy_node_pair_key(candidate))
                    || !same_tree(fy_node_pair_value(pair), fy_node_pair_value(candidate)))
                    return false;
                bool keys_match = same_comments(fy_node_pair_key(pair), fy_node_pair_key(candidate));
                if (!keys_match && first) {
                    const char* expected = node_comment(fy_node_pair_key(pair), fycp_top);
                    const char* actual   = node_comment(right, fycp_top);
                    auto*       parent   = fy_node_get_parent(right);
                    if (!actual && parent && fy_node_get_type(parent) == FYNT_SEQUENCE) {
                        void* parent_iter = nullptr;
                        if (fy_node_sequence_iterate(parent, &parent_iter) == right) actual = node_comment(parent, fycp_right);
                    }
                    keys_match = expected && actual && std::string_view(expected) == actual;
                    for (auto placement : {fycp_right, fycp_bottom}) {
                        const char* a = node_comment(fy_node_pair_key(pair), placement);
                        const char* b = node_comment(fy_node_pair_key(candidate), placement);
                        if (a && (!b || std::string_view(a) != b)) keys_match = false;
                    }
                }
                return keys_match && same_comments(fy_node_pair_value(pair), fy_node_pair_value(candidate));
            });
            if (found == right_pairs.end()) return false;
            right_pairs.erase(found);
            first = false;
        }
    }
    return true;
}


} // namespace sculk::reflection::yaml::detail
