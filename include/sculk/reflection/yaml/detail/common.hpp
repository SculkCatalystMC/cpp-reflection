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
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace sculk::reflection::yaml {

/// Specialize with matching to_/from_ functions for boolean, signed, unsigned,
/// float, string, object, array, any_number or value. The from_ function returns
/// optional<T>; object, array and value use supported C++ representation types.
/// If several categories are provided, the first in the order above is used.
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

inline bool same_tree(fy_node* left, fy_node* right) {
    if (!left || !right || fy_node_get_type(left) != fy_node_get_type(right) || node_tag(left) != node_tag(right)) return false;
    switch (fy_node_get_type(left)) {
    case FYNT_SCALAR: {
        auto a = scalar(left), b = scalar(right);
        return a && b && *a == *b && (fy_node_get_style(left) == FYNS_PLAIN) == (fy_node_get_style(right) == FYNS_PLAIN);
    }
    case FYNT_SEQUENCE: {
        if (fy_node_sequence_item_count(left) != fy_node_sequence_item_count(right)) return false;
        void* a = nullptr;
        void* b = nullptr;
        while (auto* item = fy_node_sequence_iterate(left, &a))
            if (!same_tree(item, fy_node_sequence_iterate(right, &b))) return false;
        return true;
    }
    case FYNT_MAPPING: {
        if (fy_node_mapping_item_count(left) != fy_node_mapping_item_count(right)) return false;
        void* iter = nullptr;
        while (auto* pair = fy_node_mapping_iterate(left, &iter)) {
            auto name = scalar(fy_node_pair_key(pair));
            if (!name || !same_tree(fy_node_pair_value(pair), fy_node_mapping_lookup_by_string(right, name->data(), name->size()))) return false;
        }
        return true;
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
        void* iter  = nullptr;
        bool  first = true;
        while (auto* pair = fy_node_mapping_iterate(left, &iter)) {
            auto name = scalar(fy_node_pair_key(pair));
            if (!name) return false;
            auto* other = fy_node_mapping_lookup_pair_by_string(right, name->data(), name->size());
            if (!other) return false;
            bool keys_match = same_comments(fy_node_pair_key(pair), fy_node_pair_key(other));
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
                    const char* b = node_comment(fy_node_pair_key(other), placement);
                    if (a && (!b || std::string_view(a) != b)) keys_match = false;
                }
            }
            first = false;
            if (!keys_match || !same_comments(fy_node_pair_value(pair), fy_node_pair_value(other))) return false;
        }
    }
    return true;
}


} // namespace sculk::reflection::yaml::detail
