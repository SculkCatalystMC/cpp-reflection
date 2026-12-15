// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/detail/utf8.hpp"
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sculk::reflection::properties::detail {

using reflection::detail::valid_utf8;

struct entry {
    std::string key;
    std::string value;
    std::string prefix;
};

struct document {
    std::vector<entry> entries;
    std::string        trailing;
};

inline bool whitespace(char c) { return c == ' ' || c == '\t' || c == '\f'; }
inline bool separator(char c) { return whitespace(c) || c == '=' || c == ':'; }

inline int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline void append_utf8(std::string& out, std::uint32_t c) {
    if (c <= 0x7f) out.push_back(static_cast<char>(c));
    else if (c <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (c >> 6)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else if (c <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (c >> 12)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (c >> 18)));
        out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (c & 0x3f)));
    }
}

inline std::expected<std::uint32_t, std::string> unicode_escape(std::string_view text, std::size_t& pos) {
    if (text.size() - pos < 4) return std::unexpected("incomplete Unicode escape");
    std::uint32_t code = 0;
    // decode supplies an in-range position; four remaining characters were checked.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (int i = 0; i < 4; ++i) {
        const int digit = hex_digit(text[pos++]);
        if (digit < 0) return std::unexpected("invalid Unicode escape");
        code = code * 16 + static_cast<std::uint32_t>(digit);
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return code;
}

inline std::expected<std::string, std::string> decode(std::string_view text) {
    std::string result;
    // Each escape and surrogate access is checked against the remaining input.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (std::size_t i = 0; i < text.size();) {
        char ch = text[i++];
        if (ch != '\\') {
            result.push_back(ch);
            continue;
        }
        if (i == text.size()) return std::unexpected("trailing escape");
        ch = text[i++];
        if (ch == 't') result.push_back('\t');
        else if (ch == 'n') result.push_back('\n');
        else if (ch == 'r') result.push_back('\r');
        else if (ch == 'f') result.push_back('\f');
        else if (ch == 'u') {
            auto first = unicode_escape(text, i);
            if (!first) return std::unexpected(first.error());
            auto code = *first;
            if (code >= 0xd800 && code <= 0xdbff) {
                if (text.size() - i < 2 || text[i] != '\\' || text[i + 1] != 'u') return std::unexpected("unpaired Unicode surrogate");
                i           += 2;
                auto second  = unicode_escape(text, i);
                if (!second) return std::unexpected(second.error());
                if (*second < 0xdc00 || *second > 0xdfff) return std::unexpected("unpaired Unicode surrogate");
                code = 0x10000 + ((code - 0xd800) << 10) + (*second - 0xdc00);
            } else if (code >= 0xdc00 && code <= 0xdfff) return std::unexpected("unpaired Unicode surrogate");
            append_utf8(result, code);
        } else result.push_back(ch);
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return result;
}

inline std::string escape(std::string_view text, bool key) {
    std::string result;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char ch = text[i]; // NOLINT(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- i is bounded by text.size().
        if (ch == '\\') result += "\\\\";
        else if (ch == '\t') result += "\\t";
        else if (ch == '\n') result += "\\n";
        else if (ch == '\r') result += "\\r";
        else if (ch == '\f') result += "\\f";
        else if ((key && (ch == ' ' || ch == '=' || ch == ':' || ch == '#' || ch == '!')) || (!key && i == 0 && ch == ' ')) {
            result.push_back('\\');
            result.push_back(ch);
        } else result.push_back(ch);
    }
    return result;
}

inline entry* find(document& doc, std::string_view key) {
    for (auto& item : doc.entries)
        if (item.key == key) return &item;
    return nullptr;
}
inline const entry* find(const document& doc, std::string_view key) {
    for (const auto& item : doc.entries)
        if (item.key == key) return &item;
    return nullptr;
}

inline std::expected<document, std::string> parse_document(std::string_view text) {
    if (!valid_utf8(text)) return std::unexpected("properties input contains invalid UTF-8");
    document    result;
    std::string prefix, logical;
    std::size_t pos = 0, line = 0, logical_line = 0;
    bool        continuing = false;
    // Each cursor is bounded by its corresponding input or logical line.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    while (pos < text.size()) {
        ++line;
        const auto start = pos;
        while (pos < text.size() && text[pos] != '\n' && text[pos] != '\r') ++pos;
        const auto physical = text.substr(start, pos - start);
        if (pos < text.size() && text[pos++] == '\r' && pos < text.size() && text[pos] == '\n') ++pos;
        const auto  raw   = text.substr(start, pos - start);
        std::size_t first = 0;
        while (first < physical.size() && whitespace(physical[first])) ++first;
        if (!continuing && (first == physical.size() || physical[first] == '#' || physical[first] == '!')) {
            prefix.append(raw);
            if (!raw.empty() && raw.back() != '\n' && raw.back() != '\r') prefix.push_back('\n');
            continue;
        }
        if (!continuing) logical_line = line;
        logical.append(continuing ? physical.substr(first) : physical);
        std::size_t slashes = 0;
        while (slashes < logical.size() && logical[logical.size() - slashes - 1] == '\\') ++slashes;
        continuing = slashes % 2 != 0;
        if (continuing) {
            logical.pop_back();
            if (pos < text.size()) continue;
            continuing = false;
        }
        std::size_t begin = 0;
        while (begin < logical.size() && whitespace(logical[begin])) ++begin;
        std::size_t end = begin;
        while (end < logical.size() && !separator(logical[end])) {
            if (logical[end] == '\\' && end + 1 < logical.size()) ++end;
            ++end;
        }
        auto key = decode(std::string_view(logical).substr(begin, end - begin));
        if (!key) return std::unexpected("line " + std::to_string(logical_line) + ": " + key.error());
        std::size_t value_pos = end;
        while (value_pos < logical.size() && whitespace(logical[value_pos])) ++value_pos;
        if (value_pos < logical.size() && (logical[value_pos] == '=' || logical[value_pos] == ':')) ++value_pos;
        while (value_pos < logical.size() && whitespace(logical[value_pos])) ++value_pos;
        auto value = decode(std::string_view(logical).substr(value_pos));
        if (!value) return std::unexpected("line " + std::to_string(logical_line) + ": " + value.error());
        if (auto* existing = find(result, *key)) {
            existing->value   = std::move(*value);
            existing->prefix += prefix;
        } else result.entries.push_back({std::move(*key), std::move(*value), std::move(prefix)});
        prefix.clear();
        logical.clear();
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    result.trailing = std::move(prefix);
    return result;
}

inline std::vector<std::string> comments(std::string_view prefix) {
    std::vector<std::string> result;
    std::size_t              start = 0;
    while (start < prefix.size()) {
        auto end = prefix.find_first_of("\r\n", start);
        if (end == std::string_view::npos) end = prefix.size();
        auto line = prefix.substr(start, end - start);
        while (!line.empty() && whitespace(line.front())) line.remove_prefix(1);
        if (!line.empty() && (line.front() == '#' || line.front() == '!')) result.emplace_back(line.substr(1));
        start = end;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- start is checked before access.
        while (start < prefix.size() && (prefix[start] == '\r' || prefix[start] == '\n')) ++start;
    }
    return result;
}

inline std::string comment_prefix(const std::vector<std::string>& values) {
    std::string result;
    for (const auto& value : values) {
        std::size_t start = 0;
        do {
            auto end = value.find_first_of("\r\n", start);
            result.push_back('#');
            result.append(value, start, end == std::string::npos ? std::string::npos : end - start);
            result.push_back('\n');
            if (end == std::string::npos) break;
            start = end + 1;
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- find returned end and start is checked.
            if (value[end] == '\r' && start < value.size() && value[start] == '\n') ++start;
        } while (start <= value.size());
    }
    return result;
}

inline std::string dump(const document& doc, bool ignore_comments) {
    std::string result;
    for (const auto& item : doc.entries) {
        if (!ignore_comments) result += item.prefix;
        result += escape(item.key, true);
        result.push_back('=');
        result += escape(item.value, false);
        result.push_back('\n');
    }
    if (!ignore_comments) result += doc.trailing;
    return result;
}

} // namespace sculk::reflection::properties::detail
