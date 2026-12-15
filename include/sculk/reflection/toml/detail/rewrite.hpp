// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/toml/detail/serialization.hpp"

namespace sculk::reflection::toml::detail {

inline bool has_comments(const node& value) {
    if (!value.comments().empty()) return true;
    if (value.is_array()) return std::ranges::any_of(value.as_array(std::nothrow), [](const node& child) { return has_comments(child); });
    if (value.is_table()) {
        return std::ranges::any_of(value.as_table(std::nothrow), [](const auto& entry) { return has_comments(entry.second); });
    }
    return false;
}

inline std::expected<void, std::string> merge_comments(const node& old_value, node& new_value) {
    new_value.comments() = old_value.comments();
    if (old_value.is_table() && new_value.is_table()) {
        const auto& original = old_value.as_table(std::nothrow);
        auto&       updated  = new_value.as_table(std::nothrow);
        for (const auto& [key, child] : original) {
            auto found = updated.find(key);
            if (found == updated.end()) {
                if (has_comments(child)) return std::unexpected("cannot preserve comments for removed TOML key: " + key);
            } else if (auto result = merge_comments(child, found->second); !result) {
                return std::unexpected("key '" + key + "': " + result.error());
            }
        }
    } else if (old_value.is_array() && new_value.is_array()) {
        const auto&       original = old_value.as_array(std::nothrow);
        auto&             updated  = new_value.as_array(std::nothrow);
        std::vector<bool> used(original.size());
        // used and original have equal sizes; all selected indices are checked.
        // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        for (std::size_t i = 0; i < updated.size(); ++i) {
            std::size_t match = original.size();
            for (std::size_t j = 0; j < original.size(); ++j) {
                if (!used[j] && same_tree(original[j], updated[i])) {
                    match = j;
                    break;
                }
            }
            if (match == original.size() && i < original.size() && !used[i] && original[i].is_table() && updated[i].is_table()) match = i;
            if (match != original.size()) {
                used[match] = true;
                if (auto result = merge_comments(original[match], updated[i]); !result) return result;
            }
        }
        for (std::size_t i = 0; i < original.size(); ++i)
            if (!used[i] && has_comments(original[i])) return std::unexpected("cannot preserve comments for removed TOML array item");
        // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    } else if (old_value.is_array()) {
        for (const auto& child : old_value.as_array(std::nothrow))
            if (has_comments(child)) return std::unexpected("cannot preserve comments inside replaced TOML array");
    } else if (old_value.is_table()) {
        for (const auto& [key, child] : old_value.as_table(std::nothrow)) {
            if (has_comments(child)) return std::unexpected("cannot preserve comments inside replaced TOML table: " + key);
        }
    }
    return {};
}

inline std::string_view trailing_comments(std::string_view input, const std::vector<std::size_t>& positions) {
    std::size_t end   = input.size();
    std::size_t first = end;
    bool        found = false;
    // end stays within input, and offset is checked against npos.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    while (end > 0) {
        if (input[end - 1] == '\n') --end;
        if (end > 0 && input[end - 1] == '\r') --end;
        const auto previous = end == 0 ? std::string_view::npos : input.rfind('\n', end - 1);
        const auto start    = previous == std::string_view::npos ? 0 : previous + 1;
        auto       line     = input.substr(start, end - start);
        const auto offset   = line.find_first_not_of(" \t");
        if (offset == std::string_view::npos) {
            if (found) first = start;
        } else if (line[offset] == '#' && std::binary_search(positions.begin(), positions.end(), start + offset)) {
            first = start;
            found = true;
        } else break;
        end = start;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return found ? input.substr(first) : std::string_view{};
}

inline std::expected<std::string, std::string> rewrite(std::string_view original, node updated) {
    auto old = parse_document(original);
    if (!old) return std::unexpected(old.error());
    if (auto result = merge_comments(*old, updated); !result) return std::unexpected(result.error());
    auto output = emit(updated);
    if (!output) return output;
    std::vector<std::size_t> positions;
    auto                     before       = comment_counts(original, &positions);
    auto                     after        = comment_counts(*output);
    const auto               tail         = trailing_comments(original, positions);
    const auto               tail_counts  = comment_counts(tail);
    const bool               missing_tail = std::ranges::any_of(tail_counts, [&](const auto& entry) {
        const auto& [comment, count] = entry;
        return before[comment] > after[comment] && count > 0;
    });
    if (missing_tail) {
        if (!output->empty() && output->back() != '\n') output->push_back('\n');
        output->append(tail);
        after = comment_counts(*output);
    }
    for (const auto& [comment, count] : before) {
        if (after[comment] < count) return std::unexpected("cannot safely preserve TOML comment: " + comment);
    }
    return output;
}

} // namespace sculk::reflection::toml::detail
