// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/json/detail/operations.hpp"
#include "sculk/reflection/json/options.hpp"
#include "sculk/reflection/result.hpp"
#include "sculk/reflection/utils/string_utils.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::json {

/**
 * @brief Deserialize a complete strict JSON document into an existing value.
 * @tparam T Supported reflected or container type.
 * @param value Destination. Invalid fields retain their values; other fields
 * continue to be processed, including fields of nested objects. Existing vector
 * elements are reused. Missing optionals are reset and missing variants with
 * std::monostate select that alternative.
 * @param input Complete UTF-8 JSON text.
 * @return Success, or diagnostics for invalid input or conversion failures.
 * @note Trailing content, invalid UTF-8 and non-finite
 * numbers are rejected. Optionals, sequences and tuples must be copy-constructible
 * and move-assignable to retain their previous contents on failure. Variant
 * alternatives must be default-constructible. Allocation exceptions propagate.
 * Mutable push_back/insert sequences and sets are read into a cleared copy;
 * fixed arrays and tuples retain exact-size checks. Map keys must be strings,
 * enums, booleans, integers, finite floating-point values, bidirectionally
 * string-convertible types, or have a JSON string serializer. Boolean keys are
 * "true"/"false"; numeric keys are complete decimal strings and floating
 * keys must be finite. Associative containers may provide try_emplace(key) or
 * emplace(key, value). Duplicate input or converted keys are rejected.
 * annotated comments are preserved but ignored; ranged values are clamped;
 * dispatcher listeners are invoked after a successful conversion.
 *
 * Specialize json::serializer<T> with exactly one matching to/from pair:
 * boolean, signed, unsigned, float, string, any_number, array, or object.
 * from_* returns optional<T>; nullopt reports an error. Array/object pairs use
 * a JSON-reflectable container returned by to_array/to_object. Numeric input
 * is range-checked against the from_* argument type. any_number uses strict
 * JSON number text, preserving precision. Serializers are format-specific.
 * A matching custom serializer takes precedence over wrappers and standard
 * containers; built-in arithmetic and null retain their native JSON behavior.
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
 * @brief Parse a complete strict JSON document into a new value.
 * @tparam T Default-constructible supported type.
 * @param input Complete UTF-8 JSON text.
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

/**
 * @brief Serialize a value into a reusable string buffer.
 * @tparam SortKeys Sort object keys recursively by unescaped UTF-8 bytes when
 * true. Otherwise aggregate declaration and map iteration order are used.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @param output Destination buffer, modified only on success.
 * @return Success, or a diagnostic for invalid UTF-8 or an unsupported value.
 * @note Array order is unchanged. Sorted maps require temporary storage; this
 * option does not produce canonical JSON. Allocation exceptions propagate.
 * Converted map keys are sorted after conversion and duplicate output names
 * are rejected. Array and set iteration order is unchanged.
 */
template <bool SortKeys = false, typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<void> serialize(const T& value, std::string& output, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl<SortKeys>(value, output, formatter, opts);
}
template <bool SortKeys = false, typename T>
[[nodiscard]] result_t<void> serialize(const T& value, std::string& output, const serialization_options& opts = {}) {
    return serialize<SortKeys>(value, output, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize a value to a new UTF-8 JSON string.
 * @tparam SortKeys Whether to sort object keys recursively.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @return The JSON text, or a diagnostic on failure.
 * @see serialize(const T&, std::string&)
 */
template <bool SortKeys = false, typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] result_t<std::string> serialize(const T& value, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl<SortKeys>(value, formatter, opts);
}
template <bool SortKeys = false, typename T>
[[nodiscard]] result_t<std::string> serialize(const T& value, const serialization_options& opts = {}) {
    return serialize<SortKeys>(value, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Read an entire file and deserialize its strict JSON contents.
 * @tparam T Supported reflected or container type.
 * @param value Destination, potentially partially modified on conversion failure.
 * @param path File to read; a missing file is an error.
 * @return Success, or an I/O or deserialization diagnostic.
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
 * @brief Serialize a value and write the complete JSON document to a file.
 * @tparam SortKeys Whether to sort object keys recursively.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @param path Destination file; missing parent directories are created.
 * @return Success, or a serialization or I/O diagnostic.
 * @note The document is buffered in memory and written through a temporary file.
 */
template <
    bool SortKeys = false,
    typename T,
    reflection::detail::adapters::key_formatter F>
result_t<void>
save_file(const T& value, const std::filesystem::path& path, F&& formatter, const serialization_options& opts = {}) {
    return detail::save_file_impl<SortKeys>(value, path, formatter, opts);
}
template <bool SortKeys = false, typename T>
result_t<void>
save_file(const T& value, const std::filesystem::path& path, const serialization_options& opts = {}) {
    return save_file<SortKeys>(value, path, builtin_key_formatter::default_key_formatter, opts);
}

} // namespace sculk::reflection::json