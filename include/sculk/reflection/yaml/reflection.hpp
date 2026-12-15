// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/utils/file_utils.hpp"
#include "sculk/reflection/yaml/detail/deserialization.hpp"
#include "sculk/reflection/yaml/detail/rewrite.hpp"
#include "sculk/reflection/yaml/detail/serialization.hpp"
#include "sculk/reflection/yaml/document.hpp"

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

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
[[nodiscard]] std::expected<void, std::string>
deserialize(T& value, std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    if constexpr (std::same_as<T, document>) {
        auto parsed = document::parse(input, opts);
        if (!parsed) return std::unexpected(parsed.error());
        value = std::move(*parsed);
        return {};
    } else return detail::deserialize_document(value, input, opts, formatter);
}
template <typename T>
[[nodiscard]] std::expected<void, std::string> deserialize(T& value, std::string_view input, const deserialization_options& opts = {}) {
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
[[nodiscard]] std::expected<T, std::string> parse(std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    T value{};
    if (auto result = deserialize(value, input, formatter, opts); !result) return std::unexpected(result.error());
    return value;
}
template <typename T>
[[nodiscard]] std::expected<T, std::string> parse(std::string_view input, const deserialization_options& opts = {}) {
    return parse<T>(input, builtin_key_formatter::default_key_formatter, opts);
}

/** @brief Parse every document in a YAML stream. */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] std::expected<std::vector<T>, std::string> parse_all(std::string_view input, F&& formatter, const deserialization_options& opts = {}) {
    if (!detail::valid_utf8(input)) return std::unexpected("YAML input contains invalid UTF-8");
    fy_parse_cfg config{};
    config.flags = static_cast<fy_parse_cfg_flags>(FYPCF_QUIET | FYPCF_PARSE_COMMENTS | FYPCF_KEEP_STYLE);
    std::unique_ptr<fy_parser, decltype(&fy_parser_destroy)> parser(fy_parser_create(&config), fy_parser_destroy);
    if (!parser || fy_parser_set_string(parser.get(), input.data(), input.size())) return std::unexpected("cannot initialize YAML parser");
    auto           destroy = [&](fy_document* document) { fy_parse_document_destroy(parser.get(), document); };
    std::vector<T> values;
    for (;;) {
        std::unique_ptr<fy_document, decltype(destroy)> document(fy_parse_load_document(parser.get()), destroy);
        if (!document) break;
        if constexpr (std::same_as<T, yaml::document>) {
            if (!opts.ignore_comments)
                if (auto result = detail::preserve_alias_comments(fy_document_root(document.get()), input, true); !result)
                    return std::unexpected(result.error());
            auto flags =
                static_cast<fy_emitter_cfg_flags>(FYECF_MODE_ORIGINAL | (opts.ignore_comments ? 0U : static_cast<unsigned>(FYECF_OUTPUT_COMMENTS)));
            std::unique_ptr<char, decltype(&std::free)> text(fy_emit_document_to_string(document.get(), flags), &std::free);
            if (!text) return std::unexpected("cannot emit YAML stream document");
            auto value = yaml::document::parse(text.get(), opts);
            if (!value) return std::unexpected(value.error());
            values.push_back(std::move(*value));
        } else {
            if (!opts.ignore_comments)
                if (auto result = detail::preserve_alias_comments(fy_document_root(document.get()), input); !result)
                    return std::unexpected(result.error());
            if (fy_document_resolve(document.get())) return std::unexpected("cannot resolve YAML aliases or merge keys");
            T value{};
            if (auto result = detail::read(value, fy_document_root(document.get()), opts, formatter); !result) return std::unexpected(result.error());
            values.push_back(std::move(value));
        }
    }
    if (fy_parser_get_stream_error(parser.get())) return std::unexpected("invalid YAML stream");
    return values;
}
template <typename T>
[[nodiscard]] std::expected<std::vector<T>, std::string> parse_all(std::string_view input, const deserialization_options& opts = {}) {
    return parse_all<T>(input, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Serialize a value to a UTF-8 YAML document.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @return YAML text, or a diagnostic for invalid input or an unsupported comment.
 * @note Comments in annotated values are emitted where supported by libfyaml.
 * Allocation and user callback exceptions propagate.
 */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, F&& formatter, const serialization_options& opts = {}) {
    if constexpr (std::same_as<T, document>) return value.emit(opts);
    else return detail::serialize_document(value, opts, formatter);
}
template <typename T>
[[nodiscard]] std::expected<std::string, std::string> serialize(const T& value, const serialization_options& opts = {}) {
    return serialize(value, builtin_key_formatter::default_key_formatter, opts);
}

/** @brief Serialize values as separate documents in a YAML stream. */
template <typename T, reflection::detail::adapters::key_formatter F>
[[nodiscard]] std::expected<std::string, std::string>
serialize_all(const std::vector<T>& values, F&& formatter, const serialization_options& opts = {}) {
    std::string output;
    for (const auto& value : values) {
        auto document = [&] {
            if constexpr (std::is_same_v<T, bool>) return serialize(static_cast<bool>(value), formatter, opts);
            else return serialize(value, formatter, opts);
        }();
        if (!document) return std::unexpected(document.error());
        if constexpr (!std::same_as<T, yaml::document>) output += "---\n";
        output += *document;
        if (output.back() != '\n') output += '\n';
    }
    return output;
}
template <typename T>
[[nodiscard]] std::expected<std::string, std::string> serialize_all(const std::vector<T>& values, const serialization_options& opts = {}) {
    return serialize_all(values, builtin_key_formatter::default_key_formatter, opts);
}

/**
 * @brief Read one YAML document from a file.
 * @tparam T Supported reflected or container type.
 * @param value Destination, potentially partially modified on failure.
 * @param path Input file; a missing file is an error.
 * @param error_handler Receives invalid input, or (diagnostic, optional input) for all errors.
 * @return Success, or an I/O, parsing or conversion diagnostic.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const deserialization_options& opts = {}, E&& error_handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content) {
        reflection::detail::adapters::notify_load_error(error_handler, content.error());
        return std::unexpected(content.error());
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
 * @brief Save a YAML value, preserving existing comments where they can be tracked.
 * @tparam T Supported reflected or container type.
 * @param value Value to serialize.
 * @param path Destination file; missing parent directories are created.
 * @param error_handler Receives the diagnostic, or (diagnostic, empty optional) on failure.
 * @return Success, or an I/O, serialization or safe-rewrite diagnostic.
 * @note Simple changes preserve original text. Other changes may normalize
 * formatting and resolve aliases, while matching keys and sequence elements to
 * their existing comments. A changed scalar sequence item does not inherit
 * its old comment. On conversion or rewrite failure the original file is untouched.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, F&& formatter, const serialization_options& opts = {}, E&& error_handler = nullptr) {
    auto result = [&]() -> std::expected<void, std::string> {
        auto output = serialize(value, formatter, opts);
        if (!output) return std::unexpected(output.error());
        if constexpr (!std::same_as<T, document>)
            if (opts.keep_extra_comments && !opts.ignore_comments) {
                auto existing = file_utils::read_file(path);
                if (!existing) return std::unexpected(existing.error());
                if (*existing) {
                    auto merged = detail::rewrite(**existing, *output);
                    if (!merged) return std::unexpected(merged.error());
                    output = std::move(merged);
                }
            }
        return file_utils::write_file(path, *output);
    }();
    if (!result) reflection::detail::adapters::notify_save_error(error_handler, result.error());
    return result;
}
template <typename T, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
save_file(const T& value, const std::filesystem::path& path, const serialization_options& opts = {}, E&& error_handler = nullptr) {
    return save_file(value, path, builtin_key_formatter::default_key_formatter, opts, std::forward<E>(error_handler));
}

/** @brief Load a YAML file with explicit creation and rewrite policy.
 * @param error_handler Receives invalid input before rewriting, or (diagnostic, optional input) for all errors.
 */
template <typename T, reflection::detail::adapters::key_formatter F, reflection::detail::adapters::optional_error_handler E = std::nullptr_t>
[[nodiscard]] std::expected<void, std::string>
load_file(T& value, const std::filesystem::path& path, F&& formatter, const load_options& opts, E&& error_handler = nullptr) {
    auto content = file_utils::read_file(path);
    if (!content) {
        reflection::detail::adapters::notify_load_error(error_handler, content.error());
        return std::unexpected(content.error());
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
    auto rewrite_error = [&](const std::string& error) -> std::expected<void, std::string> {
        if constexpr (reflection::detail::adapters::detailed_error_handler<E>)
            reflection::detail::adapters::notify_load_error(error_handler, error, input);
        return std::unexpected(error);
    };
    if (opts.rewrite_condition == load_options::policy::always_rewrite || opts.rewrite_condition == load_options::policy::rewrite_on_format
        || (opts.rewrite_condition == load_options::policy::rewrite_on_error && !result)) {
        auto output = serialize(value, formatter, opts.serialize);
        if (!output) return rewrite_error(output.error());
        if constexpr (!std::same_as<T, document>)
            if (*content && opts.serialize.keep_extra_comments && !opts.serialize.ignore_comments && !opts.deserialize.ignore_comments) {
                auto merged = detail::rewrite(**content, *output);
                if (merged) output = std::move(merged);
                else {
                    auto valid = detail::valid_document(**content);
                    if (!valid) return rewrite_error(valid.error());
                    if (*valid) return rewrite_error(merged.error());
                }
            }
        if (opts.rewrite_condition != load_options::policy::rewrite_on_format || !*content || **content != *output) {
            if (auto written = file_utils::write_file(path, *output); !written) return rewrite_error(written.error());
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

} // namespace sculk::reflection::yaml
