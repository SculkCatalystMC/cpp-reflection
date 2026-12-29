// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"
#include "sculk/reflection/yaml/detail/operations.hpp"
#include "sculk/reflection/yaml/document.hpp"
#include "sculk/reflection/yaml/options.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sculk::reflection::yaml {

/**
 * @brief Deserialize one UTF-8 YAML document into an existing value.
 * @tparam T Supported reflected or container type.
 * @param value Destination. Invalid fields retain their values; other fields
 * continue to be processed, including fields of nested objects. Missing optionals
 * are reset, missing variants with std::monostate select it, and existing vector
 * elements are reused.
 * @param input Complete YAML text.
 * @return Success, or parsing or conversion diagnostics.
 * @note Unknown fields are ignored by default. Ordinary value types cannot
 * represent cyclic aliases; use yaml::document for graphs and yaml::tagged<T>
 * for custom tags. Optionals, sequences and tuples must be copy-constructible
 * and move-assignable; variant alternatives must be default-constructible.
 * Maps and mutable sequences support non-string keys and custom containers;
 * specialize yaml::serializer<T> for bidirectional value and key conversion.
 * Allocation and listener exceptions propagate.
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
 * @brief Parse one YAML document into a new value.
 * @tparam T Default-constructible supported type.
 * @param input Complete UTF-8 YAML text.
 * @return The parsed value, or a diagnostic on failure.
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

/** @brief Parse every document in a YAML stream. */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<std::vector<T>> parse_all(std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    return detail::parse_all_impl<T>(input, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<std::vector<T>> parse_all(std::string_view input, const deserialization_options& opts = {}) {
    return parse_all<T>(input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize a value to a UTF-8 YAML document.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @return YAML text, or a diagnostic for invalid input or an unsupported comment.
 * @note Comments in annotated values are emitted where supported by libfyaml.
 * Allocation and formatter exceptions propagate.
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

/** @brief Serialize values as separate documents in a YAML stream. */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<std::string> serialize_all(const std::vector<T>& values, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_all_impl(values, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<std::string> serialize_all(const std::vector<T>& values, const serialization_options& opts = {}) {
    return serialize_all(values, builtin_key_formatter::default_key_formatter, opts);
}

/** @brief Serialize YAML stream documents into a caller-provided string buffer. */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void>
serialize_all(const std::vector<T>& values, std::string& output, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_all_impl(values, output, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<void>
serialize_all(const std::vector<T>& values, std::string& output, const serialization_options& opts = {}) {
    return serialize_all(values, output, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Read one YAML document from a file.
 * @tparam T Supported reflected or container type.
 * @param value Destination, potentially partially modified on failure.
 * @param path Input file; a missing file is an error.
 * @return Success, or an I/O, parsing or conversion diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const deserialization_options& opts = {}) {
    return detail::load_file_impl(value, path, formatter, opts);
}
template <typename T>
[[nodiscard]] result_t<void>
load_file(T& value, const std::filesystem::path& path, const deserialization_options& opts = {}) {
    return load_file(value, path, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Save a YAML value, preserving existing comments where they can be tracked.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @param path Destination file; missing parent directories are created.
 * @return Success, or an I/O, serialization or safe-rewrite diagnostic.
 * @note Simple changes preserve original text. Other changes may normalize
 * formatting and resolve aliases, while matching keys and sequence elements to
 * their existing comments. A changed scalar sequence item does not inherit
 * its old comment. On conversion or rewrite failure the original file is untouched.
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

} // namespace sculk::reflection::yaml
