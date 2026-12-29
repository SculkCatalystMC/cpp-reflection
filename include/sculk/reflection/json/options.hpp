// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

namespace sculk::reflection::json {

/** @brief Configure JSON serialization. */
struct serialization_options {
    /// @brief Indentation width; negative values produce compact JSON.
    int indent = -1;
    /// @brief Escape non-ASCII characters using JSON Unicode escapes.
    bool ensure_ascii = false;
    /// @brief Include null-valued object fields and map entries.
    bool keep_null = false;
    /// @brief Serialize registered enum names instead of numeric values.
    bool enum_cast_prefer_string = false;
};

/** @brief Configure JSON deserialization. */
struct deserialization_options {
    /// @brief Reject unknown fields in reflected objects.
    bool check_unknown_fields = false;
    /// @brief Report missing fields except optionals and variants containing std::monostate.
    bool check_missing_fields = false;
    /// @brief Match enum names case-sensitively.
    bool enum_cast_case_sensitive = false;
};

} // namespace sculk::reflection::json
