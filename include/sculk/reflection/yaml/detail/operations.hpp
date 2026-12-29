// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"
#include "sculk/reflection/utils/file_utils.hpp"
#include "sculk/reflection/yaml/detail/deserialization.hpp"
#include "sculk/reflection/yaml/detail/rewrite.hpp"
#include "sculk/reflection/yaml/detail/serialization.hpp"
#include "sculk/reflection/yaml/document.hpp"

#include <cstdlib>
#include <expected>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace sculk::reflection::yaml::detail {

template <typename T, typename F>
result_t<> deserialize_impl(T& value, std::string_view input, F& formatter, const deserialization_options& opts) {
    if constexpr (std::same_as<T, document>) {
        auto parsed = document::parse(input, opts);
        if (!parsed) return std::unexpected(reflection::detail::with_fallback_code(parsed.error(), error_code::parse_error));
        value = std::move(*parsed);
        return {};
    } else return detail::deserialize_document(value, input, opts, formatter);
}

template <typename T, typename F>
result_t<T> parse_impl(std::string_view input, F& formatter, const deserialization_options& opts) {
    T value{};
    if (auto result = detail::deserialize_impl(value, input, formatter, opts); !result) return std::unexpected(result.error());
    return value;
}

template <typename T, typename F>
result_t<std::vector<T>> parse_all_impl(std::string_view input, F& formatter, const deserialization_options& opts) {
    if (!valid_utf8(input)) return std::unexpected(error_info{error_code::invalid_value, "YAML input contains invalid UTF-8"});
    fy_parse_cfg config{};
    config.flags = static_cast<fy_parse_cfg_flags>(FYPCF_QUIET | FYPCF_PARSE_COMMENTS | FYPCF_KEEP_STYLE | FYPCF_ALLOW_DUPLICATE_KEYS);
    std::unique_ptr<fy_parser, decltype(&fy_parser_destroy)> parser(fy_parser_create(&config), fy_parser_destroy);
    if (!parser || fy_parser_set_string(parser.get(), input.data(), input.size()))
        return std::unexpected(error_info{error_code::parse_error, "cannot initialize YAML parser"});
    auto           destroy = [&](fy_document* document) { fy_parse_document_destroy(parser.get(), document); };
    std::vector<T> values;
    for (;;) {
        std::unique_ptr<fy_document, decltype(destroy)> document(fy_parse_load_document(parser.get()), destroy);
        if (!document) break;
        if (auto result = validate_mapping_keys(fy_document_root(document.get())); !result)
            return std::unexpected(error_info{error_code::duplicate_key, result.error()});
        if constexpr (std::same_as<T, yaml::document>) {
            if (!opts.ignore_comments)
                if (auto result = preserve_alias_comments(fy_document_root(document.get()), input, true); !result)
                    return std::unexpected(error_info{error_code::comment_merge_error, result.error()});
            auto flags =
                static_cast<fy_emitter_cfg_flags>(FYECF_MODE_ORIGINAL | (opts.ignore_comments ? 0U : static_cast<unsigned>(FYECF_OUTPUT_COMMENTS)));
            std::unique_ptr<char, decltype(&std::free)> text(fy_emit_document_to_string(document.get(), flags), &std::free);
            if (!text) return std::unexpected(error_info{error_code::serialization_error, "cannot emit YAML stream document"});
            auto value = yaml::document::parse(text.get(), opts);
            if (!value) return std::unexpected(reflection::detail::with_fallback_code(value.error(), error_code::parse_error));
            values.push_back(std::move(*value));
        } else {
            if (!opts.ignore_comments)
                if (auto result = preserve_alias_comments(fy_document_root(document.get()), input); !result)
                    return std::unexpected(error_info{error_code::comment_merge_error, result.error()});
            if (needs_document_resolution(fy_document_root(document.get())) && fy_document_resolve(document.get()))
                return std::unexpected(error_info{error_code::parse_error, "cannot resolve YAML aliases or merge keys"});
            T value{};
            if (auto result = detail::read(value, fy_document_root(document.get()), opts, formatter); !result)
                return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
            values.push_back(std::move(value));
        }
    }
    if (fy_parser_get_stream_error(parser.get())) return std::unexpected(error_info{error_code::parse_error, "invalid YAML stream"});
    return values;
}

template <typename T, typename F>
result_t<std::string> serialize_impl(const T& value, F& formatter, const serialization_options& opts) {
    if constexpr (std::same_as<T, document>) return value.emit(opts);
    else {
        auto output = detail::serialize_document(value, opts, formatter);
        if (!output) return std::unexpected(reflection::detail::with_fallback_code(output.error(), error_code::serialization_error));
        return output;
    }
}

template <typename T, typename F>
result_t<> serialize_impl(const T& value, std::string& output, F& formatter, const serialization_options& opts) {
    auto text = detail::serialize_impl(value, formatter, opts);
    if (!text) return std::unexpected(text.error());
    output = std::move(*text);
    return {};
}

template <typename T, typename F>
result_t<std::string> serialize_all_impl(const std::vector<T>& values, F& formatter, const serialization_options& opts) {
    std::string output;
    for (const auto& value : values) {
        auto document = [&] {
            if constexpr (std::is_same_v<T, bool>) return detail::serialize_impl(static_cast<bool>(value), formatter, opts);
            else return detail::serialize_impl(value, formatter, opts);
        }();
        if (!document)
            return std::unexpected(reflection::detail::with_fallback_code(document.error(), error_code::serialization_error));
        if constexpr (!std::same_as<T, yaml::document>) output += "---\n";
        output += *document;
        if (output.back() != '\n') output += '\n';
    }
    return output;
}

template <typename T, typename F>
result_t<> serialize_all_impl(const std::vector<T>& values, std::string& output, F& formatter, const serialization_options& opts) {
    auto text = detail::serialize_all_impl(values, formatter, opts);
    if (!text) return std::unexpected(text.error());
    output = std::move(*text);
    return {};
}

template <typename T, typename F>
result_t<> load_file_impl(T& value, const std::filesystem::path& path, F& formatter, const deserialization_options& opts) {
    auto content = file_utils::read_file(path);
    if (!content) return std::unexpected(content.error());
    if (!*content) {
        return std::unexpected(error_info{error_code::file_not_found, "file not found"});
    }
    return detail::deserialize_impl(value, **content, formatter, opts);
}

template <typename T, typename F>
result_t<> save_file_impl(const T& value, const std::filesystem::path& path, F& formatter, const serialization_options& opts) {
    auto result = [&]() -> result_t<> {
        auto output = detail::serialize_impl(value, formatter, opts);
        if (!output) return std::unexpected(output.error());
        if constexpr (!std::same_as<T, document>)
            if (opts.keep_extra_comments && !opts.ignore_comments) {
                auto existing = file_utils::read_file(path);
                if (!existing) return std::unexpected(existing.error());
                if (*existing) {
                    if (auto valid = valid_document(**existing); !valid)
                        return std::unexpected(error_info{error_code::parse_error, valid.error()});
                    else if (!*valid)
                        return std::unexpected(error_info{error_code::parse_error, "cannot parse existing YAML document"});
                    auto merged = rewrite(**existing, *output);
                    if (!merged)
                        return std::unexpected(error_info{error_code::comment_merge_error, merged.error()});
                    output = std::move(merged);
                }
            }
        return file_utils::write_file(path, *output);
    }();
    return result;
}

} // namespace sculk::reflection::yaml::detail
