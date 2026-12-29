// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

namespace sculk::reflection::properties {

/** @brief Settings for properties output. */
struct serialization_options {
    /// Omit comments.
    bool ignore_comments = false;
    /// Preserve comments from the existing file when saving.
    bool keep_extra_comments = true;
    /// Prefer enum names to numeric values.
    bool enum_cast_prefer_string = true;
};

/** @brief Settings for properties input. */
struct deserialization_options {
    /// Discard comments when loading annotated fields.
    bool ignore_comments = false;
    /// Match enum names case-sensitively.
    bool enum_cast_case_sensitive = false;
    /// Report missing fields other than optional and monostate variants.
    bool check_missing_fields = false;
    /// Report unknown keys.
    bool check_unknown_fields = false;
};

} // namespace sculk::reflection::properties
