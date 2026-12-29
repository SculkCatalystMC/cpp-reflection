// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

namespace sculk::reflection::yaml {

/** @brief Configure YAML serialization. */
struct serialization_options {
    /// @brief Indentation width (1-9); zero uses the backend default.
    int indent = 0;
    /// @brief Omit comments during output.
    bool ignore_comments = false;
    /// @brief Preserve existing file comments when saving.
    bool keep_extra_comments = true;
    /// @brief Include null-valued object fields and map entries.
    bool keep_null = false;
    /// @brief Serialize registered enum names instead of numeric values.
    bool enum_cast_prefer_string = true;
};

/** @brief Configure YAML deserialization. */
struct deserialization_options {
    /// @brief Discard comments during deserialization.
    bool ignore_comments = false;
    /// @brief Reject unknown fields in reflected objects.
    bool check_unknown_fields = false;
    /// @brief Report missing fields except optionals and variants containing std::monostate.
    bool check_missing_fields = false;
    /// @brief Match enum names case-sensitively.
    bool enum_cast_case_sensitive = false;
};

} // namespace sculk::reflection::yaml
