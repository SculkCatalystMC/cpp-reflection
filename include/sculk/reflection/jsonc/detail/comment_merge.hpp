// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/jsonc/detail/jsonc_header.hpp"
#include <expected>
#include <string>
#include <vector>

namespace sculk::reflection::jsonc::detail {

template <typename J>
std::expected<bool, std::string> same_comment_value(const J& left, const J& right) {
    if (left == right) return true;
    if (!left.is_number() || !right.is_number()) return false;
    auto a = left.get_any_number_string();
    if (!a) return std::unexpected(a.error().message());
    auto b = right.get_any_number_string();
    if (!b) return std::unexpected(b.error().message());
    return *a == *b;
}

template <typename J>
std::expected<void, std::string> clear_existing_comment_state(J& target, const J& source) {
    target.clear_before_comments();
    target.clear_after_comments();
    if (target.is_object() && source.is_object()) {
        auto items = source.items();
        if (!items) return std::unexpected(items.error().message());
        for (const auto& [key, value] : *items) {
            auto contains = target.contains(key);
            if (!contains) return std::unexpected(contains.error().message());
            if (!*contains) continue;
            if (auto cleared = target.clear_key_before_comments(key); !cleared) return std::unexpected(cleared.error().message());
            if (auto cleared = target.clear_key_after_comments(key); !cleared) return std::unexpected(cleared.error().message());
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- key was verified with contains().
            auto child = target[key];
            if (!child) return std::unexpected(child.error().message());
            child->get().clear_before_comments();
            child->get().clear_after_comments();
            if (auto result = clear_existing_comment_state(child->get(), value); !result) return result;
        }
    } else if (target.is_array() && source.is_array()) {
        std::vector<bool> matched(target.size());
        for (const auto& old_value : source) {
            for (std::size_t i = 0; i < target.size(); ++i) {
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- i is bounded by target.size().
                if (matched[i]) continue;
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- i is bounded by target.size().
                auto new_value = target[i];
                if (!new_value) return std::unexpected(new_value.error().message());
                auto same = same_comment_value(new_value->get(), old_value);
                if (!same) return std::unexpected(same.error());
                if (!*same) continue;
                // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- i is bounded by target.size().
                matched[i] = true;
                new_value->get().clear_before_comments();
                new_value->get().clear_after_comments();
                if (auto result = clear_existing_comment_state(new_value->get(), old_value); !result) return result;
                break;
            }
        }
    }
    return {};
}

template <typename J>
std::expected<void, std::string> merge_sequence_comments(J& target, const J& source) {
    if (target.is_object() && source.is_object()) {
        auto items = source.items();
        if (!items) return std::unexpected(items.error().message());
        for (const auto& [key, value] : *items) {
            auto contains = target.contains(key);
            if (!contains) return std::unexpected(contains.error().message());
            if (!*contains) continue;
            // JSONC object access returns an expected and is checked below.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            auto child = target[key];
            if (!child) return std::unexpected(child.error().message());
            if (auto result = merge_sequence_comments(child->get(), value); !result) return result;
        }
    } else if (target.is_array() && source.is_array()) {
        std::vector<bool> matched(target.size());
        for (const auto& old_value : source) {
            // matched has target.size() entries; JSONC indexing returns a checked expected.
            // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            for (std::size_t i = 0; i < target.size(); ++i) {
                if (matched[i]) continue;
                auto new_value = target[i];
                if (!new_value) return std::unexpected(new_value.error().message());
                auto same = same_comment_value(new_value->get(), old_value);
                if (!same) return std::unexpected(same.error());
                if (!*same) continue;
                matched[i] = true;
                new_value->get().set_before_comments(old_value.get_before_comments());
                new_value->get().set_after_comments(old_value.get_after_comments());
                if (auto result = merge_sequence_comments(new_value->get(), old_value); !result) return result;
                break;
            }
            // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        }
    }
    return {};
}

} // namespace sculk::reflection::jsonc::detail
