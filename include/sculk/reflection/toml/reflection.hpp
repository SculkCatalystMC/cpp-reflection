// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"
#include "sculk/reflection/toml/detail/operations.hpp"
#include "sculk/reflection/toml/options.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::toml {

/**
 * @brief Deserialize a TOML document into an existing value.
 * @param value Destination; invalid fields retain their original values.
 * @param input UTF-8 TOML 1.0 document.
 * @param formatter Transforms reflected field names; renamed fields bypass it.
 * @param opts Deserialization settings.
 * @return Success, or aggregated field diagnostics. Other fields are still processed.
 * @note Missing optional fields are reset and missing variants containing monostate select it.
 * TOML has no null value. Allocation and formatter exceptions propagate.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void> deserialize(T& value, std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    return detail::deserialize_impl(value, input, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<void> deserialize(T& value, std::string_view input, const deserialization_options& opts = {}) {
    return deserialize(value, input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Parse a TOML document into a newly default-constructed value.
 * @return The value or a parse or conversion diagnostic.
 * @see deserialize
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<T> parse(std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    return detail::parse_impl<T>(input, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<T> parse(std::string_view input, const deserialization_options& opts = {}) {
    return parse<T>(input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize a reflected object or map as a TOML document.
 * @return UTF-8 TOML or a diagnostic.
 * @note Empty object fields are omitted. Empty values inside arrays are errors.
 * Dates and times use toml11's local_date, local_time, local_datetime and offset_datetime types.
 * Keys are stringified; specialize toml::serializer<T> for custom values or keys.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<std::string> serialize(const T& value, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl(value, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<std::string> serialize(const T& value, const serialization_options& opts = {}) {
    return serialize(value, builtin_key_formatter::default_key_formatter, opts);
}

/** @brief Serialize a value into a caller-provided string buffer. */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void> serialize(const T& value, std::string& output, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl(value, output, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<void> serialize(const T& value, std::string& output, const serialization_options& opts = {}) {
    return serialize(value, output, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Load a TOML file into an existing value without rewriting it.
 * @param value Destination, potentially partially modified on conversion errors.
 * @param path Input file; a missing file is an error.
 * @param formatter Reflected field-name formatter.
 * @param opts Deserialization settings.
 * @return Success or an I/O, parsing or conversion diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const deserialization_options& opts = {}) {
    return detail::load_file_impl(value, path, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<void> load_file(T& value, const std::filesystem::path& path, const deserialization_options& opts = {}) {
    return load_file(value, path, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Save a TOML document, preserving existing comments when possible.
 * @param value Reflected object or string-keyed map.
 * @param path Destination file; missing parent directories are created.
 * @param formatter Reflected field-name formatter.
 * @param opts Serialization and comment settings.
 * @return An error without writing if comments cannot be safely preserved.
 * @note Existing keys take their comments from the file, including the absence of comments.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
result_t<void>
save_file(const T& value, const std::filesystem::path& path, F&& formatter, const serialization_options& opts = {}) {
    return detail::save_file_impl(value, path, formatter, opts);
}
template <typename T>
result_t<void>
save_file(const T& value, const std::filesystem::path& path, const serialization_options& opts = {}) {
    return save_file(value, path, builtin_key_formatter::default_key_formatter, opts);
}

} // namespace sculk::reflection::toml
