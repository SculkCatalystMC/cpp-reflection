// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
namespace sculk::reflection::jsonc {

/** @brief Configure JSONC serialization and file output. */
struct serialization_options {
    /// @brief Output indentation width; negative values produce compact output.
    int indent = 4;
    /// @brief Omit comments during output.
    bool ignore_comments = false;
    /// @brief Escape non-ASCII characters in output and validate UTF-8.
    bool ensure_ascii = false;
    /// @brief Include null-valued object fields and map entries.
    bool keep_null = false;
    /// @brief Merge existing file comments when saving.
    bool keep_extra_comments = true;
    /// @brief Prefer enum names over underlying numbers.
    bool enum_cast_prefer_string = true;
    /// @brief Emit multiple comments as a multiline block.
    bool multi_line_comments_format = true;
};

/** @brief Configure JSONC parsing and deserialization. */
struct deserialization_options {
    /// @brief Discard comments during parsing.
    bool ignore_comments = false;
    /// @brief Accept trailing commas.
    bool allow_trailing_comma = true;
    /// @brief Match enum names case-sensitively.
    bool enum_cast_case_sensitive = false;
    /// @brief Preserve parsed float text when conversion changes its decimal value.
    bool float_keep_precision = true;
    /// @brief Report missing fields except optionals and variants containing std::monostate.
    bool check_missing_fields = false;
    /// @brief Report unknown fields.
    bool check_unknown_fields = false;
};

} // namespace sculk::reflection::jsonc
