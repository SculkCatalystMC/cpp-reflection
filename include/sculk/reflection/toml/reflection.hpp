// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/toml/detail/deserialization.hpp"
#include "sculk/reflection/toml/detail/rewrite.hpp"
#include "sculk/reflection/utils/file_utils.hpp"

#include <filesystem>

namespace sculk::reflection::toml {

/**
 * @brief Deserialize a TOML document into an existing value.
 * @param value Destination; invalid fields retain their original values.
 * @param input UTF-8 TOML 1.0 document.
 * @param formatter Transforms reflected field names; renamed fields bypass it.
 * @param opts Deserialization settings.
 * @return Success, or aggregated field diagnostics. Other fields are still processed.
 * @note Missing optional fields are reset and missing variants containing monostate select it.
 * TOML has no null value. Allocation and user callback exceptions propagate.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] std::expected<void, std::string>
deserialize(T& value, std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    auto parsed = detail::parse_document(input);
    if (!parsed) return std::unexpected(parsed.error());
    return detail::read(value, *parsed, opts, formatter);
}
template <typename T>
[[nodiscard]] std::expected<void, std::string> deserialize(T& value, std::string_view input, const deserialization_options& opts = {}) {
    return deserialize(value, input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Parse a TOML document into a newly default-constructed value.
 * @return The value or a parse or conversion diagnostic.
 * @see deserialize
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] std::expected<T, std::string> parse(std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    T value{};
    if (auto result = deserialize(value, input, formatter, opts); !result) return std::unexpected(result.error());
    return value;
}
template <typename T>
[[nodiscard]] std::expected<T, std::string> parse(std::string_view input, const deserialization_options& opts = {}) {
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
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, F&& formatter, const serialization_options& opts = {}) {
    auto root = detail::write(value, opts, formatter);
    if (!root) return std::unexpected(root.error());
    return detail::emit(*root);
}
template <typename T>
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, const serialization_options& opts = {}) {
    return serialize(value, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Load a TOML file into an existing value without rewriting it.
 * @param value Destination, potentially partially modified on conversion errors.
 * @param path Input file; a missing file is an error.
 * @param formatter Reflected field-name formatter.
 * @param opts Deserialization settings.
 * @param handler Optional error callback, receiving input or diagnostic and input.
 * @return Success or an I/O, parsing or conversion diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const deserialization_options& opts = {}, E&& handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content || !*content) {
        std::string error = content ? "file not found" : content.error();
        reflection::detail::adapters::notify_load_error(handler, error);
        return std::unexpected(error);
    }
    auto result = deserialize(value, **content, formatter, opts);
    if (!result) reflection::detail::adapters::notify_load_error(handler, result.error(), std::string_view(**content));
    return result;
}
template <typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, const deserialization_options& opts = {}, E&& handler = nullptr) {
    return load_file(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(handler));
}

/**
 * @brief Save a TOML document, preserving existing comments when possible.
 * @param value Reflected object or string-keyed map.
 * @param path Destination file; missing parent directories are created.
 * @param formatter Reflected field-name formatter.
 * @param opts Serialization and comment settings.
 * @param handler Optional error callback.
 * @return An error without writing if comments cannot be safely preserved.
 * @note Existing keys take their comments from the file, including the absence of comments.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, F&& formatter, const serialization_options& opts = {}, E&& handler = nullptr) {
    auto result = [&]() -> std::expected<void, std::string> {
        auto root = detail::write(value, opts, formatter);
        if (!root) return std::unexpected(root.error());
        std::expected<std::string, std::string> output;
        if (opts.keep_extra_comments && !opts.ignore_comments) {
            auto old = file_utils::read_file(path);
            if (!old) return std::unexpected(old.error());
            if (*old) output = detail::rewrite(**old, std::move(*root));
            else output = detail::emit(*root);
        } else output = detail::emit(*root);
        if (!output) return std::unexpected(output.error());
        return file_utils::write_file(path, *output);
    }();
    if (!result) reflection::detail::adapters::notify_save_error(handler, result.error());
    return result;
}
template <typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, const serialization_options& opts = {}, E&& handler = nullptr) {
    return save_file(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(handler));
}

/**
 * @brief Load with configurable creation and rewrite policy.
 * @param value Destination, potentially partially modified on conversion errors.
 * @param path Input file.
 * @param formatter Reflected field-name formatter.
 * @param opts Creation, conversion and rewrite settings.
 * @param handler Optional error callback.
 * @return The load result, or a rewrite error if writing fails.
 * @note Malformed existing files are not replaced while comment preservation is enabled.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const load_options& opts, E&& handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content) {
        reflection::detail::adapters::notify_load_error(handler, content.error());
        return std::unexpected(content.error());
    }
    std::expected<void, std::string> result = std::unexpected("file not found");
    if (*content) {
        result = deserialize(value, **content, formatter, opts.deserialize);
        if (!result) reflection::detail::adapters::notify_load_error(handler, result.error(), std::string_view(**content));
    } else if (!opts.create_if_missing) {
        reflection::detail::adapters::notify_load_error(handler, result.error());
        return result;
    }
    const bool rewrite = opts.rewrite_condition == load_options::policy::always_rewrite
                      || opts.rewrite_condition == load_options::policy::rewrite_on_format
                      || (opts.rewrite_condition == load_options::policy::rewrite_on_error && !result);
    if (rewrite) {
        auto output = [&]() -> std::expected<std::string, std::string> {
            auto root = detail::write(value, opts.serialize, formatter);
            if (!root) return std::unexpected(root.error());
            if (*content && opts.serialize.keep_extra_comments && !opts.serialize.ignore_comments && !opts.deserialize.ignore_comments)
                return detail::rewrite(**content, std::move(*root));
            return detail::emit(*root);
        }();
        if (!output) {
            reflection::detail::adapters::notify_load_error(
                handler,
                output.error(),
                *content ? std::optional<std::string_view>(**content) : std::nullopt
            );
            return std::unexpected(output.error());
        }
        if (opts.rewrite_condition != load_options::policy::rewrite_on_format || !*content || **content != *output) {
            if (auto saved = file_utils::write_file(path, *output); !saved) {
                reflection::detail::adapters::notify_load_error(
                    handler,
                    saved.error(),
                    *content ? std::optional<std::string_view>(**content) : std::nullopt
                );
                return saved;
            }
        }
        if (!*content) result = {};
    }
    if (!*content && !result) reflection::detail::adapters::notify_load_error(handler, result.error());
    return result;
}
template <typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, const load_options& opts, E&& handler = nullptr) {
    return load_file(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(handler));
}

} // namespace sculk::reflection::toml
