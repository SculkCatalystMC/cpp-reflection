// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

namespace sculk::reflection::toml {

/** @brief Configure TOML serialization. */
struct serialization_options {
    /// Omit comments from output.
    bool ignore_comments = false;
    /// Preserve comments from the existing file when saving.
    bool keep_extra_comments = true;
    /// Prefer registered enum names over their numeric values.
    bool enum_cast_prefer_string = true;
};

/** @brief Configure TOML deserialization. */
struct deserialization_options {
    /// Discard parsed comments.
    bool ignore_comments = false;
    /// Report unknown reflected fields.
    bool check_unknown_fields = false;
    /// Report missing required reflected fields.
    bool check_missing_fields = false;
    /// Match enum names case-sensitively.
    bool enum_cast_case_sensitive = false;
};

} // namespace sculk::reflection::toml
