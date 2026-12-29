// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/annotated.hpp"
#include "sculk/reflection/dispatcher.hpp"
#include "sculk/reflection/fixed_number.hpp"
#include "sculk/reflection/fixed_string.hpp"
#include "sculk/reflection/jsonc/detail/operations.hpp"
#include "sculk/reflection/jsonc/options.hpp"
#include "sculk/reflection/renamed.hpp"
#include "sculk/reflection/result.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::jsonc {

/**
 * @brief Serialize a reflected value as JSONC text using a key formatter.
 * @tparam SortKeys Sort object keys when true; otherwise preserve insertion order.
 * @tparam AllowComments Include comment support in the document type.
 * @tparam T Reflected value type.
 * @tparam F Callable that formats aggregate field names.
 * @param t Value to serialize.
 * @param formatter Field-name formatter; renamed fields use their explicit names.
 * @param opts Serialization options.
 * @return JSONC text, or a diagnostic for a conversion failure.
 * @note Allocation and formatter exceptions propagate.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T, concepts::is_key_formatter F>
[[nodiscard]] result_t<std::string> serialize(const T& t, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl<SortKeys, AllowComments>(t, formatter, opts);
}

/**
 * @brief Serialize a reflected value as JSONC text using unchanged field names.
 * @tparam SortKeys Whether to sort object keys.
 * @tparam AllowComments Whether the result supports comments.
 * @tparam T Reflected value type.
 * @param t Value to serialize.
 * @param opts Serialization options.
 * @return JSONC text, or a conversion diagnostic.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T>
[[nodiscard]] result_t<std::string> serialize(const T& t, const serialization_options& opts = {}) {
    return serialize<SortKeys, AllowComments>(t, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize JSONC text into a caller-provided string buffer.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T, concepts::is_key_formatter F>
[[nodiscard]] result_t<void> serialize(const T& t, std::string& output, F&& formatter, const serialization_options& opts = {}) {
    return detail::serialize_impl<SortKeys, AllowComments>(t, output, formatter, opts);
}

template <bool SortKeys = false, bool AllowComments = true, typename T>
[[nodiscard]] result_t<void> serialize(const T& t, std::string& output, const serialization_options& opts = {}) {
    return serialize<SortKeys, AllowComments>(t, output, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Deserialize JSONC text into an existing value.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T, concepts::is_key_formatter F>
[[nodiscard]] result_t<void> deserialize(T& t, std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    return detail::deserialize_impl<SortKeys, AllowComments>(t, input, formatter, opts);
}

template <bool SortKeys = false, bool AllowComments = true, typename T>
[[nodiscard]] result_t<void> deserialize(T& t, std::string_view input, const deserialization_options& opts = {}) {
    return deserialize<SortKeys, AllowComments>(t, input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Parse JSONC text into a newly constructed value.
 */
template <typename T, bool SortKeys = false, bool AllowComments = true, concepts::is_key_formatter F>
[[nodiscard]] result_t<T> parse(std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    return detail::parse_impl<T, SortKeys, AllowComments>(input, formatter, opts);
}

template <typename T, bool SortKeys = false, bool AllowComments = true>
[[nodiscard]] result_t<T> parse(std::string_view input, const deserialization_options& opts = {}) {
    return parse<T, SortKeys, AllowComments>(input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Read a JSONC file and deserialize it without modifying the file.
 * @param t Destination; conversion failures may leave successfully read fields updated.
 * @param path Input file; a missing file is an error.
 * @param key_formatter Field-name formatter.
 * @param options Parsing and deserialization settings.
 * @return Success, or an I/O, parse, or conversion error. Structured error
 * codes and JSON Pointer paths from deserialization are forwarded unchanged.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T, concepts::is_key_formatter F>
[[nodiscard]] result_t<void> load_file(T& t, const std::filesystem::path& path, F&& key_formatter, const deserialization_options& options = {}) {
    return detail::load_file_impl<SortKeys, AllowComments>(t, path, key_formatter, options);
}

template <bool SortKeys = false, bool AllowComments = true, typename T>
[[nodiscard]] result_t<void> load_file(T& t, const std::filesystem::path& path, const deserialization_options& options = {}) {
    return load_file<SortKeys, AllowComments>(t, path, builtin_key_formatter::default_key_formatter, options);
}

/**
 * @brief Convert a reflected value to a JSONC document for direct document manipulation.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T, concepts::is_key_formatter F>
[[nodiscard]] auto serialize_document(const T& t, F&& formatter, const serialization_options& opts = {})
    -> result_t<detail::basic_jsonc<!SortKeys, AllowComments>> {
    auto result = detail::serialize_document_impl<SortKeys, AllowComments>(t, formatter, opts);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::serialization_error));
    return result;
}

template <bool SortKeys = false, bool AllowComments = true, typename T>
[[nodiscard]] auto serialize_document(const T& t, const serialization_options& opts = {}) -> result_t<detail::basic_jsonc<!SortKeys, AllowComments>> {
    return serialize_document<SortKeys, AllowComments>(t, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Deserialize a JSONC document with an explicitly selected ordering.
 * @tparam SortKeys Whether the input document uses sorted keys.
 * @tparam AllowComments Whether the document supports comments, deduced when possible.
 * @tparam T Destination type.
 * @tparam F Callable that formats aggregate field names.
 * @param t Destination. Failed fields retain their values while other fields,
 * including fields of nested objects, continue to be processed.
 * @param j Input JSONC document.
 * @param formatter Field-name formatter.
 * @param opts Deserialization options.
 * @return Success, or structured conversion diagnostics. The error code and
 * each detail's JSON Pointer path are forwarded unchanged.
 * @note Missing and null variant fields select std::monostate when available.
 * Tuple values must be copy-constructible and move-assignable; variant
 * alternatives must be default-constructible.
 */
template <bool SortKeys, bool AllowComments = true, typename T, concepts::is_key_formatter F>
[[nodiscard]] result_t<void>
deserialize_document(T& t, const detail::basic_jsonc<!SortKeys, AllowComments>& j, F&& formatter, const deserialization_options& opts = {}) {
    auto result = detail::deserialize_value(t, j, opts, formatter);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    return {};
}

/**
 * @brief Deserialize a JSONC document with explicit ordering and default field names.
 * @tparam SortKeys Whether the input document uses sorted keys.
 * @tparam AllowComments Whether the document supports comments, deduced when possible.
 * @tparam T Destination type.
 * @param t Destination, potentially partially modified on failure.
 * @param j Input JSONC document.
 * @param opts Deserialization options.
 * @return Success, or structured conversion diagnostics with JSON Pointer
 * paths forwarded unchanged.
 */
template <bool SortKeys, bool AllowComments = true, typename T>
[[nodiscard]] result_t<void>
deserialize_document(T& t, const detail::basic_jsonc<!SortKeys, AllowComments>& j, const deserialization_options& opts = {}) {
    return deserialize_document<SortKeys, AllowComments>(t, j, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Deserialize a JSONC document with deduced ordering and a key formatter.
 * @tparam T Destination type.
 * @tparam PreserveInsertionOrder Whether the input preserves insertion order.
 * @tparam AllowComments Whether the input supports comments.
 * @tparam F Callable that formats aggregate field names.
 * @param t Destination, potentially partially modified on failure.
 * @param j Input JSONC document.
 * @param formatter Field-name formatter.
 * @param opts Deserialization options.
 * @return Success, or a conversion diagnostic.
 * @note Backend ordering is deduced separately because !SortKeys cannot be deduced.
 */
template <typename T, bool PreserveInsertionOrder, bool AllowComments, concepts::is_key_formatter F>
[[nodiscard]] result_t<void> deserialize_document(
    T&                                                                t,
    const detail::basic_jsonc<PreserveInsertionOrder, AllowComments>& j,
    F&&                                                               formatter,
    const deserialization_options&                                    opts = {}
) {
    auto result = detail::deserialize_value(t, j, opts, formatter);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    return {};
}

/**
 * @brief Deserialize a JSONC document with deduced ordering and default field names.
 * @tparam T Destination type.
 * @tparam PreserveInsertionOrder Whether the input preserves insertion order.
 * @tparam AllowComments Whether the input supports comments.
 * @param t Destination, potentially partially modified on failure.
 * @param j Input JSONC document.
 * @param opts Deserialization options.
 * @return Success, or a conversion diagnostic.
 */
template <typename T, bool PreserveInsertionOrder, bool AllowComments>
[[nodiscard]] result_t<void>
deserialize_document(T& t, const detail::basic_jsonc<PreserveInsertionOrder, AllowComments>& j, const deserialization_options& opts = {}) {
    return deserialize_document(t, j, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize a value and save it as a JSONC file.
 * @tparam SortKeys Use sorted object keys when true.
 * @tparam AllowComments Enable comment handling.
 * @tparam T Reflected value type.
 * @tparam F Callable that formats field names.
 * @param t Value to save.
 * @param path Destination file.
 * @param key_formatter Field-name formatter.
 * @param options Serialization and comment-merge options.
 * @return Success, or a diagnostic for conversion, existing-file parsing or I/O.
 * @note Existing comments are merged when enabled; the file is written through
 * the common temporary-file utility. Existing JSONC is parsed with trailing
 * commas and comments enabled.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T, concepts::is_key_formatter F>
result_t<void> save_file(const T& t, const std::filesystem::path& path, F&& key_formatter, const serialization_options& options = {}) {
    return detail::save_file_impl<SortKeys, AllowComments>(t, path, key_formatter, options);
}

/**
 * @brief Save a reflected value as JSONC using the default field-name formatter.
 * @tparam SortKeys Use sorted object keys when true.
 * @tparam AllowComments Enable comment handling.
 * @tparam T Reflected value type.
 * @param t Value to save.
 * @param path Destination file.
 * @param options Serialization and comment-merge options.
 * @return Success, or a diagnostic.
 */
template <bool SortKeys = false, bool AllowComments = true, typename T>
result_t<void> save_file(const T& t, const std::filesystem::path& path, const serialization_options& options = {}) {
    return save_file<SortKeys, AllowComments>(t, path, builtin_key_formatter::default_key_formatter, options);
}

} // namespace sculk::reflection::jsonc