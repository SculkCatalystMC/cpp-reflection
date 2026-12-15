// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <cstddef>
#include <string_view>

namespace sculk::reflection::detail {

inline bool valid_utf8(std::string_view text) {
    std::size_t i = 0;
    // The leading byte and continuation count are checked before indexing.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    while (i < text.size()) {
        const auto first = static_cast<unsigned char>(text[i++]);
        if (first < 0x80) continue;
        std::size_t count{};
        unsigned    value{}, minimum{};
        if (first >= 0xc2 && first <= 0xdf) {
            count   = 1;
            value   = first & 0x1f;
            minimum = 0x80;
        } else if (first >= 0xe0 && first <= 0xef) {
            count   = 2;
            value   = first & 0x0f;
            minimum = 0x800;
        } else if (first >= 0xf0 && first <= 0xf4) {
            count   = 3;
            value   = first & 0x07;
            minimum = 0x10000;
        } else return false;
        if (text.size() - i < count) return false;
        for (std::size_t j = 0; j < count; ++j) {
            const auto next = static_cast<unsigned char>(text[i++]);
            if ((next & 0xc0) != 0x80) return false;
            value = (value << 6) | (next & 0x3f);
        }
        if (value < minimum || value > 0x10ffff || (value >= 0xd800 && value <= 0xdfff)) return false;
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return true;
}

} // namespace sculk::reflection::detail
