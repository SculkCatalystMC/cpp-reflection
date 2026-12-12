// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/properties/detail/conversion.hpp"
#include "sculk/reflection/utils/file_utils.hpp"
#include <filesystem>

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
[[nodiscard]] std::expected<void, std::string>
deserialize(T& value, std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    auto doc = detail::parse_document(input);
    if (!doc) return std::unexpected(doc.error());
    return detail::read_object(value, *doc, opts, formatter);
}
template <typename T>
[[nodiscard]] std::expected<void, std::string> deserialize(T& value, std::string_view input, const deserialization_options& opts = {}) {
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
 * @brief Serialize a flat aggregate as properties text.
 * @param value Source object.
 * @param formatter Field-name formatter.
 * @param opts Output settings.
 * @return Properties text or a conversion diagnostic.
 * @note Empty optionals and monostate alternatives are written as empty values, with the key retained.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, F&& formatter, const serialization_options& opts = {}) {
    detail::document doc;
    if (auto result = detail::write_object(value, doc, opts, formatter, false); !result) return std::unexpected(result.error());
    return detail::dump(doc, opts.ignore_comments);
}
template <typename T>
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, const serialization_options& opts = {}) {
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
[[nodiscard]] std::expected<void, std::string> serialize(const T& value, std::string& output, F&& formatter, const serialization_options& opts = {}) {
    auto result = serialize(value, formatter, opts);
    if (!result) return std::unexpected(result.error());
    output = std::move(*result);
    return {};
}
template <typename T>
[[nodiscard]] std::expected<void, std::string> serialize(const T& value, std::string& output, const serialization_options& opts = {}) {
    return serialize(value, output, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Load a properties file without rewriting it.
 * @param value Destination object.
 * @param path Input file.
 * @param formatter Field-name formatter.
 * @param opts Input settings.
 * @param error_handler Optional simple or detailed error callback.
 * @return Success, or an I/O, parsing or conversion diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const deserialization_options& opts = {}, E&& error_handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content || !*content) {
        std::string error = content ? "file not found" : content.error();
        reflection::detail::adapters::notify_load_error(error_handler, error);
        return std::unexpected(std::move(error));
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
 * @brief Save an aggregate, preserving existing key and trailing comments where possible.
 * @param value Source object.
 * @param path Destination file.
 * @param formatter Field-name formatter.
 * @param opts Output settings.
 * @param error_handler Optional error callback.
 * @return Success, or an I/O, parsing or serialization diagnostic.
 * @note Unknown keys are preserved. An invalid existing file is not replaced.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, F&& formatter, const serialization_options& opts = {}, E&& error_handler = nullptr) {
    auto result = [&]() -> std::expected<void, std::string> {
        auto content = file_utils::read_file(path);
        if (!content) return std::unexpected(content.error());
        detail::document doc;
        if (*content) {
            auto parsed = detail::parse_document(**content);
            if (!parsed) return std::unexpected(parsed.error());
            doc = std::move(*parsed);
        }
        if (auto written = detail::write_object(value, doc, opts, formatter, true); !written) return written;
        return file_utils::write_file(path, detail::dump(doc, opts.ignore_comments));
    }();
    if (!result) reflection::detail::adapters::notify_save_error(error_handler, result.error());
    return result;
}
template <typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, const serialization_options& opts = {}, E&& error_handler = nullptr) {
    return save_file(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(error_handler));
}

/**
 * @brief Load a file with explicit creation and rewrite policy.
 * @param value Destination object.
 * @param path Input and possible output file.
 * @param formatter Field-name formatter.
 * @param opts Load and rewrite settings.
 * @param error_handler Optional error callback.
 * @return The input diagnostic even when rewriting succeeds, or a rewrite error.
 * @note Existing comments and unknown keys are retained when the input parses successfully.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const load_options& opts, E&& error_handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content) {
        reflection::detail::adapters::notify_load_error(error_handler, content.error());
        return std::unexpected(content.error());
    }
    detail::document                 doc;
    std::expected<void, std::string> result;
    if (*content) {
        auto parsed = detail::parse_document(**content);
        if (!parsed) result = std::unexpected(parsed.error());
        else {
            doc    = std::move(*parsed);
            result = detail::read_object(value, doc, opts.deserialize, formatter);
        }
    } else result = std::unexpected("file not found");
    const std::optional<std::string_view> input = *content ? std::optional<std::string_view>(**content) : std::nullopt;
    if (!result && (*content || !opts.create_if_missing)) reflection::detail::adapters::notify_load_error(error_handler, result.error(), input);
    if (!*content && !opts.create_if_missing) return result;
    const bool rewrite = opts.rewrite_condition == load_options::policy::always_rewrite
                      || opts.rewrite_condition == load_options::policy::rewrite_on_format
                      || (opts.rewrite_condition == load_options::policy::rewrite_on_error && !result);
    if (rewrite) {
        auto written = detail::write_object(value, doc, opts.serialize, formatter, true);
        if (!written) {
            reflection::detail::adapters::notify_load_error(error_handler, written.error(), input);
            return written;
        }
        auto output = detail::dump(doc, opts.serialize.ignore_comments);
        if (opts.rewrite_condition != load_options::policy::rewrite_on_format || !*content || output != **content) {
            if (auto saved = file_utils::write_file(path, output); !saved) {
                reflection::detail::adapters::notify_load_error(error_handler, saved.error(), input);
                return saved;
            }
        }
        if (!*content) result = {};
    }
    if (!*content && !result) reflection::detail::adapters::notify_load_error(error_handler, result.error());
    return result;
}
template <typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, const load_options& opts, E&& error_handler = nullptr) {
    return load_file(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(error_handler));
}

} // namespace sculk::reflection::properties
