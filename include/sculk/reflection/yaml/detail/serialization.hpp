// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/yaml/detail/common.hpp"

namespace sculk::reflection::yaml::detail {

template <typename T>
std::expected<void, std::string> write_key_comments(const T& value, fy_node* key) {
    using V = std::remove_cvref_t<T>;
    if constexpr (traits::renamed_traits<V>::value || tagged_traits<V>::value) return write_key_comments(value.storage(), key);
    else if constexpr (annotated_traits<V>::value) {
        std::string comments;
        for (const auto& comment : value.get_comments()) {
            if (!valid_utf8(comment)) return std::unexpected("YAML comment contains invalid UTF-8");
            if (!comments.empty()) comments += '\n';
            comments += comment;
        }
        if (!comments.empty()) {
            auto* token = fy_node_get_start_token(key);
            if (!token || fy_token_set_comment(token, fycp_top, comments.data(), comments.size()))
                return std::unexpected("cannot attach YAML comments");
        }
    }
    return {};
}

template <typename T>
std::expected<node_ptr, std::string> custom_comments(const T& value, std::expected<node_ptr, std::string> result, bool attach_comments) {
    if constexpr (tagged_traits<T>::value) {
        if (result && !value.tag.empty()) {
            if (value.tag.front() != '!' || !valid_utf8(value.tag) || fy_node_set_tag(result->get(), value.tag.data(), value.tag.size()))
                return std::unexpected("invalid YAML tag");
        }
    }
    if constexpr (annotated_traits<T>::value) {
        if (result && attach_comments) {
            if (fy_node_get_type(result->get()) == FYNT_MAPPING) {
                void* iter  = nullptr;
                auto* first = fy_node_mapping_iterate(result->get(), &iter);
                auto* key   = first ? fy_node_pair_key(first) : nullptr;
                if (const char* comment = node_comment(key, fycp_top)) {
                    std::string text(comment);
                    auto*       key_token   = fy_node_get_start_token(key);
                    auto*       value_token = fy_node_get_start_token(fy_node_pair_value(first));
                    if (!key_token || !value_token || fy_token_set_comment(key_token, fycp_top, nullptr, 0)
                        || fy_token_set_comment(value_token, fycp_right, text.data(), text.size()))
                        return std::unexpected("cannot attach YAML mapping field comment");
                }
            }
            if (auto comments = write_key_comments(value, result->get()); !comments) return std::unexpected(comments.error());
        }
    }
    return result;
}

template <typename T, typename F>
std::expected<node_ptr, std::string> write(
    fy_document*                 doc,
    const T&                     value,
    const serialization_options& opts,
    F&                           formatter,
    bool                         attach_comments   = true,
    bool                         comment_container = false
) {
    attach_comments = attach_comments && !opts.ignore_comments;
    using V         = std::remove_cvref_t<T>;
    if constexpr (
        (traits::renamed_traits<V>::value || annotated_traits<V>::value || ranged_traits<V>::value || dispatcher_traits<V>::value
         || tagged_traits<V>::value)
        && !has_custom<V>
    ) {
        auto result =
            write(doc, value.storage(), opts, formatter, attach_comments, comment_container || (annotated_traits<V>::value && attach_comments));
        if constexpr (tagged_traits<V>::value) {
            if (result && !value.tag.empty()) {
                if (value.tag.front() != '!' || !valid_utf8(value.tag) || fy_node_set_tag(result->get(), value.tag.data(), value.tag.size()))
                    return std::unexpected("invalid YAML tag");
            }
        }
        if constexpr (annotated_traits<V>::value) {
            if (result && attach_comments) {
                if (fy_node_get_type(result->get()) == FYNT_MAPPING) {
                    void*       iter    = nullptr;
                    auto*       first   = fy_node_mapping_iterate(result->get(), &iter);
                    auto*       key     = first ? fy_node_pair_key(first) : nullptr;
                    const char* comment = node_comment(key, fycp_top);
                    if (comment) {
                        std::string text(comment);
                        auto*       key_token   = fy_node_get_start_token(key);
                        auto*       value_token = fy_node_get_start_token(fy_node_pair_value(first));
                        if (!key_token || !value_token || fy_token_set_comment(key_token, fycp_top, nullptr, 0)
                            || fy_token_set_comment(value_token, fycp_right, text.data(), text.size()))
                            return std::unexpected("cannot attach YAML mapping field comment");
                    }
                }
                if (auto comments = write_key_comments(value, result->get()); !comments) return std::unexpected(comments.error());
            }
        }
        return result;
    } else if constexpr (has_custom<V> && extended::representation<serializer, V>().first == extended::conversion_kind::any_number) {
        auto text = extended::to_representation<serializer>(value);
        if (!extended::valid_number(text)) return std::unexpected("invalid number from custom YAML serializer");
        node_ptr result(fy_node_create_scalar_copy(doc, text.data(), text.size()), fy_node_free);
        if (!result) return std::unexpected("cannot allocate YAML scalar");
        return custom_comments(value, std::move(result), attach_comments);
    } else if constexpr (has_custom<V>) {
        return custom_comments(
            value,
            write(doc, extended::to_representation<serializer>(value), opts, formatter, attach_comments, comment_container),
            attach_comments
        );
    } else if constexpr (traits::optional_traits<V>::value) {
        if (value) return write(doc, *value, opts, formatter);
        return write(doc, nullptr, opts, formatter);
    } else if constexpr (traits::variant_traits<V>::value) {
        if (value.valueless_by_exception()) return std::unexpected("variant has no value");
        return std::visit([&](const auto& item) { return write(doc, item, opts, formatter, attach_comments, comment_container); }, value);
    } else if constexpr (std::same_as<V, std::monostate>) {
        return write(doc, nullptr, opts, formatter, attach_comments, comment_container);
    } else if constexpr (extended::string_convertible<V>) {
        return write(doc, std::string(value), opts, formatter, attach_comments, comment_container);
    } else if constexpr (
        traits::sequence_traits<V>::value || traits::vector_bool_traits<V>::value || traits::tuple_traits<V>::value
        || traits::valarray_traits<V>::value || extended::sequence<V>
    ) {
        node_ptr result(comment_container ? fy_node_build_from_string(doc, "[]", 2) : fy_node_create_sequence(doc), fy_node_free);
        if (!result) return std::unexpected("cannot allocate YAML sequence");
        std::expected<void, std::string> status{};
        auto                             append = [&](const auto& element) {
            if (!status) return;
            auto child = write(doc, element, opts, formatter);
            if (!child) {
                status = std::unexpected(child.error());
                return;
            }
            if (fy_node_sequence_append(result.get(), child->get())) {
                status = std::unexpected("cannot append YAML sequence item");
                return;
            }
            (void)child->release();
        };
        if constexpr (traits::tuple_traits<V>::value) std::apply([&](const auto&... items) { (append(items), ...); }, value);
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
        return result;
    } else if constexpr (extended::associative<V> || (std::is_aggregate_v<V> && std::is_class_v<V>)) {
        node_ptr result(comment_container ? fy_node_build_from_string(doc, "{}", 2) : fy_node_create_mapping(doc), fy_node_free);
        if (!result) return std::unexpected("cannot allocate YAML mapping");
        std::expected<void, std::string> status;
        std::vector<fy_node*>            keys;
        auto                             make_string_key = [&](std::string text) -> std::expected<node_ptr, std::string> {
            if (!valid_utf8(text)) return std::unexpected("YAML key contains invalid UTF-8");
            node_ptr key(fy_node_create_scalar_copy(doc, text.data(), text.size()), fy_node_free);
            if (!key) return std::unexpected("cannot allocate YAML key");
            if (resolved_key_tag(key.get(), text) != "tag:yaml.org,2002:str") fy_node_set_style(key.get(), FYNS_DOUBLE_QUOTED);
            return key;
        };
        auto append_entry = [&](const auto& entry_key, const auto& element) {
            if (!status) return;
            if (!opts.keep_null && is_null_field(element)) return;
            using Key = std::remove_cvref_t<decltype(entry_key)>;
            auto key  = [&]() -> std::expected<node_ptr, std::string> {
                if constexpr (has_custom<Key>) {
                    if constexpr (extended::representation<serializer, Key>().first == extended::conversion_kind::string)
                        return make_string_key(extended::to_representation<serializer>(entry_key));
                    else return write(doc, entry_key, opts, formatter);
                } else if constexpr (std::same_as<Key, std::string>) return make_string_key(entry_key);
                else if constexpr (extended::string_convertible<Key>) return make_string_key(std::string(entry_key));
                else return write(doc, entry_key, opts, formatter);
            }();
            auto child = write(doc, element, opts, formatter, false, comment_container);
            if (!key || !child) {
                status = std::unexpected(key ? child.error() : key.error());
                return;
            }
            if (std::ranges::any_of(keys, [&](fy_node* existing) { return same_key(existing, key->get()); })) {
                status = std::unexpected("duplicate YAML mapping key");
                return;
            }
            if (!opts.ignore_comments) {
                if (auto comments = write_key_comments(element, key->get()); !comments) {
                    status = std::unexpected(comments.error());
                    return;
                }
            }
            if (fy_node_mapping_append(result.get(), key->get(), child->get())) {
                status = std::unexpected("cannot append YAML mapping");
                return;
            }
            keys.push_back(key->get());
            (void)key->release(); // NOLINT(bugprone-unused-return-value) -- ownership passed to the mapping
            (void)child->release();
        };
        auto append_field = [&](std::string_view name, const auto& element) {
            if (!status || (!opts.keep_null && is_null_field(element))) return;
            if (!valid_utf8(name)) {
                status = std::unexpected("YAML key contains invalid UTF-8");
                return;
            }
            node_ptr key(fy_node_create_scalar_copy(doc, name.data(), name.size()), fy_node_free);
            auto     child = write(doc, element, opts, formatter, false, comment_container);
            if (!key || !child) {
                status = std::unexpected(child ? "cannot allocate YAML key" : child.error());
                return;
            }
            if (std::ranges::any_of(keys, [&](fy_node* existing) { return same_key(existing, key.get()); })) {
                status = std::unexpected("duplicate YAML mapping key");
                return;
            }
            if (!opts.ignore_comments) {
                if (auto comments = write_key_comments(element, key.get()); !comments) {
                    status = std::unexpected(comments.error());
                    return;
                }
            }
            if (fy_node_mapping_append(result.get(), key.get(), child->get())) {
                status = std::unexpected("cannot append YAML mapping");
                return;
            }
            keys.push_back(key.get());
            (void)key.release(); // NOLINT(bugprone-unused-return-value) -- ownership passed to the mapping
            (void)child->release();
        };
        if constexpr (traits::map_traits<V>::value) {
            for (const auto& [key, element] : value) append_entry(key, element);
        } else if constexpr (extended::associative<V>) {
            for (const auto& [key, element] : value) append_entry(key, element);
        } else {
            constexpr auto count = aggregate::count<V>();
            static_assert(traits::unique_field_names<V>(std::make_index_sequence<count>{}), "YAML fields must have distinct names");
            auto names = traits::formatted_field_names<V>(formatter, std::make_index_sequence<count>{});
            if (!names) return std::unexpected(names.error());
            auto fields = aggregate::fields(value);
            [&]<std::size_t... I>(std::index_sequence<I...>) {
                (append_field(std::get<I>(*names), *aggregate::pointer_at<I>(fields)), ...);
            }(std::make_index_sequence<count>{});
        }
        if (!status) return std::unexpected(status.error());
        return result;
    } else {
        std::string text;
        bool        quoted = false;
        if constexpr (std::same_as<V, std::nullptr_t> || std::same_as<V, std::monostate>) text = "null";
        else if constexpr (std::same_as<V, bool>) text = value ? "true" : "false";
        else if constexpr (std::same_as<V, std::string>) {
            if (!valid_utf8(value)) return std::unexpected("YAML string contains invalid UTF-8");
            text   = value;
            quoted = true;
        } else if constexpr (std::is_enum_v<V>) {
            if (opts.enum_cast_prefer_string) {
                if (auto name = enum_detail::to_name(value)) {
                    text   = *name;
                    quoted = true;
                }
            }
            if (!quoted) text = std::to_string(std::to_underlying(value));
        } else if constexpr (std::is_arithmetic_v<V>) {
            if constexpr (std::is_floating_point_v<V>) {
                if (std::isnan(value)) text = ".nan";
                else if (std::isinf(value)) text = std::signbit(value) ? "-.inf" : ".inf";
            }
            if (text.empty()) {
                char buffer[128];
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic) -- the offset is the buffer size.
                auto [end, error] = std::to_chars(buffer, buffer + sizeof(buffer), value);
                if (error != std::errc{}) return std::unexpected("cannot format YAML number");
                text.assign(buffer, end);
            }
        } else static_assert(!sizeof(V), "This type is not supported by YAML reflection");
        if (!valid_utf8(text)) return std::unexpected("YAML scalar contains invalid UTF-8");
        node_ptr result(fy_node_create_scalar_copy(doc, text.data(), text.size()), fy_node_free);
        if (!result) return std::unexpected("cannot allocate YAML scalar");
        if (quoted) fy_node_set_style(result.get(), FYNS_DOUBLE_QUOTED);
        return result;
    }
}

template <typename T, typename F>
[[nodiscard]] std::expected<std::string, std::string> serialize_document(const T& value, const serialization_options& opts, F& formatter) {
    if (opts.indent < 0 || opts.indent > 9) return std::unexpected("YAML indentation must be between 0 and 9");
    fy_parse_cfg config{};
    config.flags = static_cast<fy_parse_cfg_flags>(FYPCF_QUIET | FYPCF_PARSE_COMMENTS | FYPCF_KEEP_STYLE | FYPCF_ALLOW_DUPLICATE_KEYS);
    document_ptr document(fy_document_create(&config), fy_document_destroy);
    if (!document) return std::unexpected("cannot create YAML document");
    auto root = write(document.get(), value, opts, formatter);
    if (!root) return std::unexpected(root.error());
    if (fy_document_set_root(document.get(), root->get())) return std::unexpected("cannot set YAML document root");
    (void)root->release();
    auto flags = static_cast<fy_emitter_cfg_flags>(FYECF_MODE_ORIGINAL | FYECF_OUTPUT_COMMENTS | FYECF_INDENT(opts.indent));
    std::unique_ptr<char, decltype(&std::free)> output(fy_emit_document_to_string(document.get(), flags), &std::free);
    if (!output) return std::unexpected("cannot emit YAML document");
    std::string result(output.get());
    if (!valid_utf8(result)) return std::unexpected("YAML output contains invalid UTF-8");
    document_ptr check(fy_document_build_from_string(&config, result.data(), result.size()), fy_document_destroy);
    if (check)
        if (auto keys = validate_mapping_keys(fy_document_root(check.get())); !keys) return std::unexpected(keys.error());
    if (!check || !same_tree(fy_document_root(document.get()), fy_document_root(check.get()))
        || !same_comments(fy_document_root(document.get()), fy_document_root(check.get())))
        return std::unexpected("emitted YAML failed verification");
    return result;
}


} // namespace sculk::reflection::yaml::detail
