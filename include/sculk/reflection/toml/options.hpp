// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <cstdint>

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

/** @brief Configure file creation and rewriting when loading. */
struct load_options {
    /// Controls when a loaded document is rewritten.
    enum class policy : std::uint8_t { always_rewrite, rewrite_on_format, rewrite_on_error, never_rewrite };
    /// Options used to read the existing document.
    deserialization_options deserialize{};
    /// Options used for a rewrite.
    serialization_options serialize{};
    /// Allow a missing file to be created when the policy permits writing.
    bool create_if_missing = true;
    /// Select the rewrite policy; defaults to always rewriting.
    policy rewrite_condition = policy::always_rewrite;
};

} // namespace sculk::reflection::toml
