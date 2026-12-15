// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/json/options.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::json::detail {

inline void format_output(std::string& output, const serialization_options& opts) {
    if (!opts.ensure_ascii && opts.indent < 0) return;
    std::string result;
    result.reserve(output.size());
    bool        in_string = false;
    bool        escaped   = false;
    std::size_t depth     = 0;
    auto        newline   = [&] {
        result.push_back('\n');
        result.append(depth * static_cast<std::size_t>(opts.indent), ' ');
    };
    auto append_hex = [&](std::uint32_t value) {
        constexpr char hex[]  = "0123456789abcdef";
        result               += "\\u";
        for (int shift = 12; shift >= 0; shift -= 4) result.push_back(hex[(value >> shift) & 0xf]);
    };
    // The builder validates UTF-8 before formatting, so multibyte sequences are complete.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (std::size_t i = 0; i < output.size(); ++i) {
        const auto ch = static_cast<unsigned char>(output[i]);
        if (opts.ensure_ascii && ch >= 0x80) {
            std::uint32_t codepoint{};
            std::size_t   count{};
            if (ch < 0xe0) {
                codepoint = ch & 0x1f;
                count     = 1;
            } else if (ch < 0xf0) {
                codepoint = ch & 0x0f;
                count     = 2;
            } else {
                codepoint = ch & 0x07;
                count     = 3;
            }
            for (std::size_t j = 0; j < count; ++j) codepoint = (codepoint << 6) | (static_cast<unsigned char>(output[++i]) & 0x3f);
            if (codepoint <= 0xffff) append_hex(codepoint);
            else {
                codepoint -= 0x10000;
                append_hex(0xd800 + (codepoint >> 10));
                append_hex(0xdc00 + (codepoint & 0x3ff));
            }
            continue;
        }
        if (in_string) {
            result.push_back(static_cast<char>(ch));
            if (escaped) escaped = false;
            else if (ch == '\\') escaped = true;
            else if (ch == '"') in_string = false;
            continue;
        }
        if (ch == '"') {
            in_string = true;
            result.push_back('"');
        } else if (opts.indent >= 0 && (ch == '{' || ch == '[')) {
            result.push_back(static_cast<char>(ch));
            if (i + 1 < output.size() && output[i + 1] != (ch == '{' ? '}' : ']')) {
                ++depth;
                newline();
            } else if (i + 1 < output.size()) {
                result.push_back(output[++i]);
            }
        } else if (opts.indent >= 0 && (ch == '}' || ch == ']')) {
            --depth;
            newline();
            result.push_back(static_cast<char>(ch));
        } else if (opts.indent >= 0 && ch == ',') {
            result.push_back(',');
            newline();
        } else if (opts.indent >= 0 && ch == ':') {
            result += ": ";
        } else result.push_back(static_cast<char>(ch));
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    output = std::move(result);
}

} // namespace sculk::reflection::json::detail
