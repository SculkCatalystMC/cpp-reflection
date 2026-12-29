// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/yaml/detail/deserialization.hpp"

#include <ranges>

namespace sculk::reflection::yaml::detail {

struct scalar_edit {
    std::size_t begin;
    std::size_t end;
    std::string replacement;
};

inline std::expected<bool, std::string> valid_document(std::string_view input) {
    if (!valid_utf8(input)) return false;
    fy_parse_cfg config{};
    config.flags = static_cast<fy_parse_cfg_flags>(FYPCF_QUIET | FYPCF_PARSE_COMMENTS | FYPCF_KEEP_STYLE | FYPCF_ALLOW_DUPLICATE_KEYS);
    std::unique_ptr<fy_parser, decltype(&fy_parser_destroy)> parser(fy_parser_create(&config), fy_parser_destroy);
    if (!parser || fy_parser_set_string(parser.get(), input.data(), input.size())) return std::unexpected("cannot initialize YAML parser");
    auto                                            destroy = [&](fy_document* document) { fy_parse_document_destroy(parser.get(), document); };
    std::unique_ptr<fy_document, decltype(destroy)> first(fy_parse_load_document(parser.get()), destroy);
    if (!first) return false;
    if (!validate_mapping_keys(fy_document_root(first.get()))) return false;
    std::unique_ptr<fy_document, decltype(destroy)> extra(fy_parse_load_document(parser.get()), destroy);
    return !extra && !fy_parser_get_stream_error(parser.get());
}

inline bool has_comments(fy_node* node) {
    if (!node) return false;
    for (auto placement : {fycp_top, fycp_right, fycp_bottom})
        if (node_comment(node, placement)) return true;
    void* iter = nullptr;
    if (fy_node_get_type(node) == FYNT_SEQUENCE) {
        while (auto* item = fy_node_sequence_iterate(node, &iter))
            if (has_comments(item)) return true;
    } else if (fy_node_get_type(node) == FYNT_MAPPING) {
        while (auto* pair = fy_node_mapping_iterate(node, &iter))
            if (has_comments(fy_node_pair_key(pair)) || has_comments(fy_node_pair_value(pair))) return true;
    }
    return false;
}

inline fy_node_pair* last_mapping_pair(fy_node* node) {
    if (!node || fy_node_get_type(node) != FYNT_MAPPING) return nullptr;
    void*         iter = nullptr;
    fy_node_pair* last = nullptr;
    while (auto* pair = fy_node_mapping_iterate(node, &iter)) last = pair;
    return last;
}

inline std::expected<void, std::string> copy_comments(fy_node* source, fy_node* target) {
    auto* token = fy_node_get_start_token(target);
    if (!token) return std::unexpected("cannot attach YAML comments");
    for (auto placement : {fycp_top, fycp_right, fycp_bottom}) {
        const char* text = node_comment(source, placement);
        auto*       last = placement == fycp_bottom ? last_mapping_pair(source) : nullptr;
        if (text && last && fy_node_is_alias(fy_node_pair_value(last))) {
            if (const char* key_comment = node_comment(fy_node_pair_key(last), fycp_top)) {
                std::string_view top(key_comment), bottom(text);
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- the size comparison bounds the index.
                if (top == bottom || (top.size() > bottom.size() && top.ends_with(bottom) && top[top.size() - bottom.size() - 1] == '\n')) continue;
            }
        }
        auto* end_token   = fy_node_get_end_token(target);
        auto* destination = placement == fycp_bottom && end_token ? end_token : token;
        if (!text) {
            if ((fy_token_get_comment(token, placement) && fy_token_set_comment(token, placement, nullptr, 0))
                || (end_token && end_token != token && fy_token_get_comment(end_token, placement)
                    && fy_token_set_comment(end_token, placement, nullptr, 0)))
                return std::unexpected("cannot remove YAML comments");
        } else {
            auto* other = destination == token ? end_token : token;
            if ((other && other != destination && fy_token_get_comment(other, placement) && fy_token_set_comment(other, placement, nullptr, 0))
                || fy_token_set_comment(destination, placement, text, std::char_traits<char>::length(text)))
                return std::unexpected("cannot copy YAML comments");
        }
    }
    return {};
}

inline std::expected<void, std::string> merge_comments(fy_node* source, fy_node* target, bool copy_self = true) {
    if (!source || !target) return std::unexpected("missing YAML node");
    if (copy_self)
        if (auto result = copy_comments(source, target); !result) return result;
    if (fy_node_is_alias(source)) {
        auto* resolved = fy_node_resolve_alias(source);
        if (!resolved) return std::unexpected("cannot resolve existing YAML alias");
        return merge_comments(resolved, target, false);
    }
    if (fy_node_get_type(source) == FYNT_MAPPING && fy_node_get_type(target) == FYNT_MAPPING) {
        std::vector<fy_node_pair*> target_pairs;
        void*                      target_iter = nullptr;
        while (auto* pair = fy_node_mapping_iterate(target, &target_iter)) target_pairs.push_back(pair);
        std::vector<fy_node*> seen;
        void*                 iter = nullptr;
        while (auto* pair = fy_node_mapping_iterate(source, &iter)) {
            auto* source_key = fy_node_pair_key(pair);
            if (std::ranges::any_of(seen, [&](fy_node* previous) { return same_key(previous, source_key); }))
                return std::unexpected("duplicate YAML mapping key");
            seen.push_back(source_key);
            auto other = std::find_if(target_pairs.begin(), target_pairs.end(), [&](fy_node_pair* candidate) {
                return same_key(source_key, fy_node_pair_key(candidate));
            });
            if (other == target_pairs.end()) continue;
            auto* target_pair = *other;
            target_pairs.erase(other);
            if (auto result = merge_comments(source_key, fy_node_pair_key(target_pair)); !result) return result;
            auto* old_value = fy_node_pair_value(pair);
            if (fy_node_is_alias(old_value)) {
                std::string comments;
                if (const char* top = node_comment(fy_node_pair_key(target_pair), fycp_top)) comments = top;
                for (auto placement : {fycp_top, fycp_right, fycp_bottom})
                    if (const char* text = node_comment(old_value, placement)) {
                        if (!comments.empty()) comments += '\n';
                        comments += text;
                    }
                if (!comments.empty()) {
                    auto* token = fy_node_get_start_token(fy_node_pair_key(target_pair));
                    if (!token || fy_token_set_comment(token, fycp_top, comments.data(), comments.size()))
                        return std::unexpected("cannot preserve YAML alias comments");
                }
                if (auto result = merge_comments(old_value, fy_node_pair_value(target_pair), false); !result) return result;
            } else {
                auto* new_value = fy_node_pair_value(target_pair);
                if (auto result = merge_comments(old_value, new_value); !result) return result;
                const char* inline_comment = fy_node_get_type(old_value) != FYNT_SCALAR && fy_node_get_style(old_value) == FYNS_FLOW
                                               ? node_comment(old_value, fycp_right)
                                               : nullptr;
                if (inline_comment) {
                    auto*       key_token   = fy_node_get_start_token(fy_node_pair_key(target_pair));
                    auto*       value_token = fy_node_get_start_token(new_value);
                    auto*       end_token   = fy_node_get_end_token(new_value);
                    std::string comments;
                    if (const char* top = node_comment(fy_node_pair_key(target_pair), fycp_top)) {
                        comments  = top;
                        comments += '\n';
                    }
                    comments += inline_comment;
                    if (!key_token || !value_token || fy_token_set_comment(key_token, fycp_top, comments.data(), comments.size())
                        || (fy_token_get_comment(value_token, fycp_right) && fy_token_set_comment(value_token, fycp_right, nullptr, 0))
                        || (end_token && end_token != value_token && fy_token_get_comment(end_token, fycp_right)
                            && fy_token_set_comment(end_token, fycp_right, nullptr, 0)))
                        return std::unexpected("cannot preserve YAML collection comment");
                }
            }
        }
    } else if (fy_node_get_type(source) == FYNT_SEQUENCE && fy_node_get_type(target) == FYNT_SEQUENCE) {
        std::vector<fy_node*> old_items, new_items;
        void*                 iter = nullptr;
        while (auto* item = fy_node_sequence_iterate(source, &iter)) old_items.push_back(item);
        iter = nullptr;
        while (auto* item = fy_node_sequence_iterate(target, &iter)) new_items.push_back(item);
        std::vector<bool> used(new_items.size());
        std::vector<bool> matched(old_items.size());
        // The tracking vectors mirror the item vectors and each loop bounds its indices.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        for (std::size_t i = 0; i < old_items.size(); ++i) {
            for (std::size_t j = 0; j < new_items.size(); ++j) {
                if (used[j] || !same_tree(old_items[i], new_items[j])) continue;
                if (auto result = merge_comments(old_items[i], new_items[j]); !result) return result;
                used[j]    = true;
                matched[i] = true;
                break;
            }
        }
        for (std::size_t i = 0; i < old_items.size() && i < new_items.size(); ++i) {
            if (!matched[i] && !used[i] && fy_node_get_type(old_items[i]) == FYNT_MAPPING && fy_node_get_type(new_items[i]) == FYNT_MAPPING) {
                if (auto result = merge_comments(old_items[i], new_items[i]); !result) return result;
            }
            // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        }
    }
    return {};
}

inline std::expected<std::string, std::string>
rewrite_tree(fy_document* original, fy_document* target, const fy_parse_cfg& config, std::string_view input) {
    document_ptr resolved(fy_document_build_from_string(&config, input.data(), input.size()), fy_document_destroy);
    if (!resolved) return std::unexpected("cannot parse existing YAML document");
    if (needs_document_resolution(fy_document_root(resolved.get())) && fy_document_resolve(resolved.get()))
        return std::unexpected("cannot resolve existing YAML aliases");
    if (auto result = preserve_alias_comments(fy_document_root(original), input); !result) return std::unexpected(result.error());
    if (auto result = merge_comments(fy_document_root(original), fy_document_root(target)); !result) return std::unexpected(result.error());
    auto                                        flags = static_cast<fy_emitter_cfg_flags>(FYECF_MODE_ORIGINAL | FYECF_OUTPUT_COMMENTS);
    std::unique_ptr<char, decltype(&std::free)> emitted(fy_emit_document_to_string(target, flags), &std::free);
    if (!emitted) return std::unexpected("cannot emit rewritten YAML");
    std::string output(emitted.get());
    std::size_t suffix = input.size();
    // suffix and end remain within input and are checked before decrementing.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    while (suffix) {
        std::size_t end = suffix;
        if (end && input[end - 1] == '\n') --end;
        if (end && input[end - 1] == '\r') --end;
        auto start = end ? input.rfind('\n', end - 1) : std::string_view::npos;
        start      = start == std::string_view::npos ? 0 : start + 1;
        auto line  = input.substr(start, end - start);
        if (!line.empty() && line.front() != '#') break;
        suffix = start;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    if (suffix < input.size() && !output.ends_with(input.substr(suffix))) output.append(input.substr(suffix));
    document_ptr check(fy_document_build_from_string(&config, output.data(), output.size()), fy_document_destroy);
    if (!check || !same_tree(fy_document_root(target), fy_document_root(check.get()))
        || !same_comments(fy_document_root(target), fy_document_root(check.get())))
        return std::unexpected("rewritten YAML failed verification");
    return output;
}

inline std::expected<void, std::string> collect_edits(fy_node* old_node, fy_node* new_node, std::string_view input, std::vector<scalar_edit>& edits) {
    if (!old_node || !new_node || fy_node_is_alias(old_node) || fy_node_get_anchor(old_node) || fy_node_get_tag_token(old_node))
        return std::unexpected("cannot safely rewrite YAML aliases, anchors, or tags");
    const auto type = fy_node_get_type(old_node);
    if (type != fy_node_get_type(new_node)) return std::unexpected("cannot safely rewrite a changed YAML structure");
    if (type == FYNT_SCALAR) {
        const auto style = fy_node_get_style(old_node);
        if (style != FYNS_PLAIN && style != FYNS_SINGLE_QUOTED && style != FYNS_DOUBLE_QUOTED)
            return std::unexpected("cannot safely rewrite this YAML scalar style");
        auto*       token = fy_node_get_scalar_token(old_node);
        const auto* start = token ? fy_token_start_mark(token) : nullptr;
        const auto* end   = token ? fy_token_end_mark(token) : nullptr;
        if (!start || !end || start->line != end->line || start->input_pos >= end->input_pos || end->input_pos > input.size())
            return std::unexpected("cannot safely locate YAML scalar");
        const auto original = input.substr(start->input_pos, end->input_pos - start->input_pos);
        if (original.find('#') != std::string_view::npos || original.find('\n') != std::string_view::npos
            || original.find('\r') != std::string_view::npos)
            return std::unexpected("cannot safely rewrite YAML scalar containing a comment or line break");
        std::unique_ptr<char, decltype(&std::free)> replacement(fy_emit_node_to_string(new_node, FYECF_MODE_FLOW_ONELINE), &std::free);
        if (!replacement) return std::unexpected("cannot emit replacement YAML scalar");
        std::string text(replacement.get());
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
        if (text.empty() || text.find('\n') != std::string::npos || text.find('\r') != std::string::npos)
            return std::unexpected("replacement YAML scalar is not a single line");
        edits.push_back({start->input_pos, end->input_pos, std::move(text)});
        return {};
    }
    if (type == FYNT_SEQUENCE) {
        const auto old_count = fy_node_sequence_item_count(old_node);
        const auto new_count = fy_node_sequence_item_count(new_node);
        if (old_count != new_count) {
            if (old_count > new_count || fy_node_get_style(old_node) != FYNS_FLOW)
                return std::unexpected("cannot safely rewrite this resized YAML sequence");
            void* old_iter = nullptr;
            void* new_iter = nullptr;
            while (auto* old_item = fy_node_sequence_iterate(old_node, &old_iter)) {
                auto* new_item = fy_node_sequence_iterate(new_node, &new_iter);
                if (!same_tree(old_item, new_item)) {
                    if (fy_node_get_type(old_item) == FYNT_SCALAR && has_comments(old_item))
                        return std::unexpected("cannot safely change a commented YAML sequence item");
                    if (auto result = collect_edits(old_item, new_item, input, edits); !result) return result;
                }
            }
            auto*       end_token = fy_node_get_end_token(old_node);
            const auto* mark      = end_token ? fy_token_start_mark(end_token) : nullptr;
            // The mark and previous position are checked before indexing.
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            if (!mark || mark->input_pos >= input.size() || input[mark->input_pos] != ']')
                return std::unexpected("cannot safely locate YAML sequence end");
            std::size_t previous = mark->input_pos;
            while (previous
                   && (input[previous - 1] == ' ' || input[previous - 1] == '\t' || input[previous - 1] == '\r' || input[previous - 1] == '\n'))
                --previous;
            if (previous && input[previous - 1] == ',') return std::unexpected("cannot safely append after a YAML trailing comma");
            // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            std::string addition;
            bool        needs_comma = old_count != 0;
            while (auto* new_item = fy_node_sequence_iterate(new_node, &new_iter)) {
                if (has_comments(new_item)) return std::unexpected("cannot safely append a commented YAML item");
                std::unique_ptr<char, decltype(&std::free)> item(fy_emit_node_to_string(new_item, FYECF_MODE_FLOW_ONELINE), &std::free);
                if (!item) return std::unexpected("cannot emit YAML sequence item");
                std::string text(item.get());
                while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
                if (text.empty() || text.find_first_of("\r\n") != std::string::npos) return std::unexpected("cannot safely emit YAML sequence item");
                if (needs_comma) addition += ", ";
                addition    += text;
                needs_comma  = true;
            }
            edits.push_back({mark->input_pos, mark->input_pos, std::move(addition)});
            return {};
        }
        void* old_iter = nullptr;
        void* new_iter = nullptr;
        while (auto* old_item = fy_node_sequence_iterate(old_node, &old_iter)) {
            auto* new_item = fy_node_sequence_iterate(new_node, &new_iter);
            if (fy_node_get_type(old_item) == FYNT_SCALAR && !same_tree(old_item, new_item) && has_comments(old_item))
                return std::unexpected("cannot safely change a commented YAML sequence item");
            if (auto result = collect_edits(old_item, new_item, input, edits); !result) return result;
        }
        return {};
    }
    if (type != FYNT_MAPPING || fy_node_mapping_item_count(old_node) != fy_node_mapping_item_count(new_node))
        return std::unexpected("cannot safely rewrite a changed YAML mapping");
    std::vector<fy_node_pair*> new_pairs;
    void*                      new_iter = nullptr;
    while (auto* pair = fy_node_mapping_iterate(new_node, &new_iter)) new_pairs.push_back(pair);
    std::vector<fy_node*> seen;
    void*                 iter = nullptr;
    while (auto* pair = fy_node_mapping_iterate(old_node, &iter)) {
        auto* key = fy_node_pair_key(pair);
        if (fy_node_get_anchor(key) || fy_node_get_tag_token(key)) return std::unexpected("cannot safely rewrite YAML mapping key");
        if (std::ranges::any_of(seen, [&](fy_node* previous) { return same_key(previous, key); }))
            return std::unexpected("duplicate YAML mapping key");
        seen.push_back(key);
        auto replacement =
            std::find_if(new_pairs.begin(), new_pairs.end(), [&](fy_node_pair* candidate) { return same_key(key, fy_node_pair_key(candidate)); });
        if (replacement == new_pairs.end()) return std::unexpected("cannot safely rewrite a changed YAML mapping");
        auto* new_pair = *replacement;
        new_pairs.erase(replacement);
        if (auto result = collect_edits(fy_node_pair_value(pair), fy_node_pair_value(new_pair), input, edits); !result) return result;
    }
    return {};
}

inline std::expected<std::string, std::string> rewrite(std::string_view input, std::string_view replacement) {
    if (!valid_utf8(input)) return std::unexpected("existing YAML contains invalid UTF-8");
    fy_parse_cfg config{};
    config.flags =
        static_cast<fy_parse_cfg_flags>(FYPCF_QUIET | FYPCF_PARSE_COMMENTS | FYPCF_KEEP_STYLE | FYPCF_CREATE_MARKERS | FYPCF_ALLOW_DUPLICATE_KEYS);
    std::unique_ptr<fy_parser, decltype(&fy_parser_destroy)> parser(fy_parser_create(&config), fy_parser_destroy);
    if (!parser || fy_parser_set_string(parser.get(), input.data(), input.size())) return std::unexpected("cannot initialize YAML parser");
    auto                                            destroy = [&](fy_document* document) { fy_parse_document_destroy(parser.get(), document); };
    std::unique_ptr<fy_document, decltype(destroy)> original(fy_parse_load_document(parser.get()), destroy);
    if (!original) return std::unexpected("cannot parse existing YAML document");
    if (auto keys = validate_mapping_keys(fy_document_root(original.get())); !keys) return std::unexpected(keys.error());
    std::unique_ptr<fy_document, decltype(destroy)> extra(fy_parse_load_document(parser.get()), destroy);
    if (extra || fy_parser_get_stream_error(parser.get())) return std::unexpected("invalid or multiple YAML documents");
    document_ptr target(fy_document_build_from_string(&config, replacement.data(), replacement.size()), fy_document_destroy);
    if (!target) return std::unexpected("cannot parse serialized YAML document");
    if (auto keys = validate_mapping_keys(fy_document_root(target.get())); !keys) return std::unexpected(keys.error());
    std::vector<scalar_edit> edits;
    if (auto result = collect_edits(fy_document_root(original.get()), fy_document_root(target.get()), input, edits); !result)
        return rewrite_tree(original.get(), target.get(), config, input);
    std::ranges::sort(edits, {}, &scalar_edit::begin);
    std::string output(input);
    std::size_t end = output.size();
    for (const auto& edit : std::views::reverse(edits)) {
        if (edit.end > end) return std::unexpected("overlapping YAML scalar locations");
        output.replace(edit.begin, edit.end - edit.begin, edit.replacement);
        end = edit.begin;
    }
    document_ptr check(fy_document_build_from_string(&config, output.data(), output.size()), fy_document_destroy);
    if (!check || !same_tree(fy_document_root(check.get()), fy_document_root(target.get())))
        return std::unexpected("rewritten YAML failed verification");
    if (auto keys = validate_mapping_keys(fy_document_root(check.get())); !keys) return std::unexpected(keys.error());
    return output;
}


} // namespace sculk::reflection::yaml::detail
