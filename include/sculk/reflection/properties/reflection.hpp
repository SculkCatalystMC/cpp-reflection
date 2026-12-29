// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/properties/detail/operations.hpp"
#include "sculk/reflection/properties/options.hpp"
#include "sculk/reflection/result.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::properties {

/**
 * @brief Deserialize a properties document into a flat aggregate.
 * @param value Destination. Invalid fields retain their values while other fields are processed.
 * @param input UTF-8 properties text; Unicode escapes are decoded to UTF-8.
 * @param formatter Formatter for field names; renamed fields retain their explicit name.
 * @param opts Input settings.
 * @return Success, or parsing or accumulated field errors.
 * @note Empty values reset optionals and select monostate variants. Other variant
 * alternatives are tried in declaration order. Containers and nested objects are unsupported.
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
 * @brief Parse a properties document into a newly constructed aggregate.
 * @param input UTF-8 properties text.
 * @param formatter Field-name formatter.
 * @param opts Input settings.
 * @return The populated object or a diagnostic.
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
 * @brief Serialize a flat aggregate as properties text.
 * @param value Source object.
 * @param formatter Field-name formatter.
 * @param opts Output settings.
 * @return Properties text or a conversion diagnostic.
 * @note Empty optionals and monostate alternatives are written as empty values, with the key retained.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<std::string> serialize(const T& value, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl(value, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<std::string> serialize(const T& value, const serialization_options& opts = {}) {
    return serialize(value, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize an aggregate into a string buffer.
 * @param value Source object.
 * @param output Destination buffer, modified only on success.
 * @param formatter Field-name formatter.
 * @param opts Output settings.
 * @return Success or a conversion diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void> serialize(const T& value, std::string& output, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl(value, output, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<void> serialize(const T& value, std::string& output, const serialization_options& opts = {}) {
    return serialize(value, output, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Load a properties file without rewriting it.
 * @param value Destination object.
 * @param path Input file.
 * @param formatter Field-name formatter.
 * @param opts Input settings.
 * @return Success, or an I/O, parsing or conversion diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void> load_file(T& value, const std::filesystem::path& path, F&& formatter, const deserialization_options& opts = {}) {
    return detail::load_file_impl(value, path, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<void> load_file(T& value, const std::filesystem::path& path, const deserialization_options& opts = {}) {
    return load_file(value, path, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Save an aggregate, preserving existing key and trailing comments where possible.
 * @param value Source object.
 * @param path Destination file.
 * @param formatter Field-name formatter.
 * @param opts Output settings.
 * @return Success, or an I/O, parsing or serialization diagnostic.
 * @note Output keys come from the object. Existing comments, including their absence,
 * take precedence when merging is enabled. An invalid existing file is not replaced
 * unless comment merging is disabled.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
result_t<void> save_file(const T& value, const std::filesystem::path& path, F&& formatter, const serialization_options& opts = {}) {
    return detail::save_file_impl(value, path, formatter, opts);
}
template <typename T>
result_t<void> save_file(const T& value, const std::filesystem::path& path, const serialization_options& opts = {}) {
    return save_file(value, path, builtin_key_formatter::default_key_formatter, opts);
}

} // namespace sculk::reflection::properties
