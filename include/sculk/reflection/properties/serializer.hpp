// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

namespace sculk::reflection::properties {

/**
 * @brief Customize conversion of a field to and from a properties value.
 * @tparam T The field type.
 * @note Specializations provide to_string(const T&) returning a string and
 * from_string(std::string_view) returning std::optional<T>.
 */
template <typename T>
struct serializer {};

} // namespace sculk::reflection::properties
