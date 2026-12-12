// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <cstdint>

namespace sculk::reflection::properties {

/** @brief Settings for properties output. */
struct serialization_options {
    /// Omit comments.
    bool ignore_comments = false;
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

/** @brief Settings for file loading and rewriting. */
struct load_options {
    /// When to rewrite the input file.
    enum class policy : std::uint8_t { always_rewrite, rewrite_on_format, rewrite_on_error, never_rewrite };
    /// Input settings.
    deserialization_options deserialize{};
    /// Output settings.
    serialization_options serialize{};
    /// Create a missing file when rewriting is enabled.
    bool create_if_missing = true;
    /// Rewrite policy.
    policy rewrite_condition = policy::always_rewrite;
};

} // namespace sculk::reflection::properties
