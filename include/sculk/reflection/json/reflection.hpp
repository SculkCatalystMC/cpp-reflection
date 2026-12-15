// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/json/detail/deserialization.hpp"
#include "sculk/reflection/json/detail/format.hpp"
#include "sculk/reflection/json/detail/serialization.hpp"
#include "sculk/reflection/utils/file_utils.hpp"
#include "sculk/reflection/utils/string_utils.hpp"

#include <expected>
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
[[nodiscard]] std::expected<void, std::string>
deserialize(T& value, std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    simdjson::padded_string padded(input);
    if (!padded.data()) return std::unexpected("failed to allocate JSON input buffer");
    simdjson::ondemand::parser   parser;
    simdjson::ondemand::document document;
    if (auto error = parser.iterate(padded).get(document)) return detail::json_error(error);
    if (auto result = detail::read_value(value, document, opts, formatter); !result) return result;
    if (!document.at_end()) return std::unexpected("trailing content after JSON document");
    return {};
}
template <typename T>
[[nodiscard]] std::expected<void, std::string> deserialize(T& value, std::string_view input, const deserialization_options& opts = {}) {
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
[[nodiscard]] std::expected<T, std::string> parse(std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    T value{};
    if (auto result = deserialize(value, input, formatter, opts); !result) return std::unexpected(std::move(result.error()));
    return value;
}
template <typename T>
[[nodiscard]] std::expected<T, std::string> parse(std::string_view input, const deserialization_options& opts = {}) {
    return parse<T>(input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize a value into a reusable string buffer.
 * @tparam SortKeys Sort object keys recursively by unescaped UTF-8 bytes when
 * true. Otherwise aggregate declaration and map iteration order are used.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @param output Destination buffer, which may be modified on failure.
 * @return Success, or a diagnostic for invalid UTF-8 or an unsupported value.
 * @note Array order is unchanged. Sorted maps require temporary storage; this
 * option does not produce canonical JSON. Allocation exceptions propagate.
 * Converted map keys are sorted after conversion and duplicate output names
 * are rejected. Array and set iteration order is unchanged.
 */
template <bool SortKeys = false, typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] std::expected<void, std::string> serialize(const T& value, std::string& output, F&& formatter, const serialization_options& opts = {}) {
    simdjson::builder::string_builder builder;
    if (auto result = detail::write_value<SortKeys>(builder, value, opts, formatter); !result) return result;
    if (!builder.validate_unicode()) return std::unexpected("JSON output contains invalid UTF-8");
    if (auto error = builder.move_to(output)) return detail::json_error(error);
    detail::format_output(output, opts);
    return {};
}
template <bool SortKeys = false, typename T>
[[nodiscard]] std::expected<void, std::string> serialize(const T& value, std::string& output, const serialization_options& opts = {}) {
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
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, F&& formatter, const serialization_options& opts = {}) {
    std::string output;
    if (auto result = serialize<SortKeys>(value, output, formatter, opts); !result) return std::unexpected(std::move(result.error()));
    return output;
}
template <bool SortKeys = false, typename T>
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, const serialization_options& opts = {}) {
    return serialize<SortKeys>(value, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Read an entire file and deserialize its strict JSON contents.
 * @tparam T Supported reflected or container type.
 * @param value Destination, potentially partially modified on parse failure.
 * @param path File to read; a missing file is an error.
 * @param error_handler Receives invalid input, or (diagnostic, optional input) for all errors.
 * @return Success, or an I/O or deserialization diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const deserialization_options& opts = {}, E&& error_handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content) {
        reflection::detail::adapters::notify_load_error(error_handler, content.error());
        return std::unexpected(std::move(content.error()));
    }
    if (!*content) {
        reflection::detail::adapters::notify_load_error(error_handler, "file not found");
        return std::unexpected("file not found");
    }
    auto result = deserialize(value, **content, formatter, opts);
    if (!result) reflection::detail::adapters::notify_load_error(error_handler, result.error(), std::string_view(**content));
    return result;
}
template <typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, const deserialization_options& opts = {}, E&& error_handler = nullptr) {
    return load_file(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(error_handler));
}

/**
 * @brief Serialize a value and write the complete JSON document to a file.
 * @tparam SortKeys Whether to sort object keys recursively.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @param path Destination file; missing parent directories are created.
 * @param error_handler Receives the diagnostic, or (diagnostic, empty optional) on failure.
 * @return Success, or a serialization or I/O diagnostic.
 * @note The document is buffered in memory and written through a temporary file.
 */
template <
    bool SortKeys = false,
    typename T,
    reflection::detail::adapters::key_formatter          F,
    reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, F&& formatter, const serialization_options& opts = {}, E&& error_handler = nullptr) {
    auto result = [&]() -> std::expected<void, std::string> {
        auto content = serialize<SortKeys>(value, formatter, opts);
        if (!content) return std::unexpected(std::move(content.error()));
        return file_utils::write_file(path, *content);
    }();
    if (!result) reflection::detail::adapters::notify_save_error(error_handler, result.error());
    return result;
}
template <bool SortKeys = false, typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, const serialization_options& opts = {}, E&& error_handler = nullptr) {
    return save_file<SortKeys>(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(error_handler));
}

/** @brief Load a JSON file with explicit creation and rewrite policy.
 * @param error_handler Receives invalid input before rewriting, or (diagnostic, optional input) for all errors.
 */
template <
    bool SortKeys = false,
    typename T,
    reflection::detail::adapters::key_formatter          F,
    reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const load_options& opts, E&& error_handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content) {
        reflection::detail::adapters::notify_load_error(error_handler, content.error());
        return std::unexpected(std::move(content.error()));
    }
    std::expected<void, std::string> result;
    if (*content) result = deserialize(value, **content, formatter, opts.deserialize);
    else {
        result = std::unexpected("file not found");
        if (!opts.create_if_missing) {
            reflection::detail::adapters::notify_load_error(error_handler, result.error());
            return result;
        }
    }
    const std::optional<std::string_view> input = *content ? std::optional<std::string_view>(**content) : std::nullopt;
    if (*content && !result) reflection::detail::adapters::notify_load_error(error_handler, result.error(), input);
    if (opts.rewrite_condition == load_options::policy::always_rewrite || opts.rewrite_condition == load_options::policy::rewrite_on_format
        || (opts.rewrite_condition == load_options::policy::rewrite_on_error && !result)) {
        auto output = serialize<SortKeys>(value, formatter, opts.serialize);
        if (!output) {
            if constexpr (reflection::detail::adapters::detailed_error_handler<E>)
                reflection::detail::adapters::notify_load_error(error_handler, output.error(), input);
            return std::unexpected(std::move(output.error()));
        }
        if (opts.rewrite_condition != load_options::policy::rewrite_on_format || !*content || **content != *output) {
            if (auto written = file_utils::write_file(path, *output); !written) {
                if constexpr (reflection::detail::adapters::detailed_error_handler<E>)
                    reflection::detail::adapters::notify_load_error(error_handler, written.error(), input);
                return written;
            }
        }
        if (!*content) result = {};
    }
    if (!*content && !result) reflection::detail::adapters::notify_load_error(error_handler, result.error());
    return result;
}
template <bool SortKeys = false, typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, const load_options& opts, E&& error_handler = nullptr) {
    return load_file<SortKeys>(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(error_handler));
}

} // namespace sculk::reflection::json