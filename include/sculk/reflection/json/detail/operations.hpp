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
#include "sculk/reflection/result.hpp"
#include "sculk/reflection/utils/file_utils.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::json::detail {

template <typename T, typename F>
result_t<> deserialize_impl(T& value, std::string_view input, F& formatter, const deserialization_options& opts) {
    simdjson::padded_string padded(input);
    if (!padded.data()) return std::unexpected(error_info{error_code::parse_error, "failed to allocate JSON input buffer"});
    simdjson::ondemand::parser   parser;
    simdjson::ondemand::document document;
    if (auto error = parser.iterate(padded).get(document))
        return std::unexpected(error_info{error_code::parse_error, std::string(simdjson::error_message(error))});
    if (auto result = detail::read_value(value, document, opts, formatter); !result) {
        simdjson::dom::parser  syntax_parser;
        simdjson::dom::element syntax_document;
        if (auto error = syntax_parser.parse(padded).get(syntax_document))
            return std::unexpected(error_info{error_code::parse_error, std::string(simdjson::error_message(error))});
        return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    }
    if (!document.at_end()) return std::unexpected(error_info{error_code::parse_error, "trailing content after JSON document"});
    return {};
}

template <typename T, typename F>
result_t<T> parse_impl(std::string_view input, F& formatter, const deserialization_options& opts) {
    T value{};
    if (auto result = detail::deserialize_impl(value, input, formatter, opts); !result) return std::unexpected(std::move(result.error()));
    return value;
}

template <bool SortKeys, typename T, typename F>
result_t<> serialize_impl(const T& value, std::string& output, F& formatter, const serialization_options& opts) {
    simdjson::builder::string_builder builder;
    if (auto result = detail::write_value<SortKeys>(builder, value, opts, formatter); !result)
        return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::serialization_error));
    if (!builder.validate_unicode()) return std::unexpected(error_info{error_code::invalid_value, "JSON output contains invalid UTF-8"});
    std::string serialized;
    if (auto error = builder.move_to(serialized))
        return std::unexpected(error_info{error_code::serialization_error, std::string(simdjson::error_message(error))});
    format_output(serialized, opts);
    output = std::move(serialized);
    return {};
}

template <bool SortKeys, typename T, typename F>
result_t<std::string> serialize_impl(const T& value, F& formatter, const serialization_options& opts) {
    std::string output;
    if (auto result = detail::serialize_impl<SortKeys>(value, output, formatter, opts); !result) return std::unexpected(std::move(result.error()));
    return output;
}

template <typename T, typename F>
result_t<> load_file_impl(T& value, const std::filesystem::path& path, F& formatter, const deserialization_options& opts) {
    auto content = file_utils::read_file(path);
    if (!content) return std::unexpected(std::move(content.error()));
    if (!*content) {
        return std::unexpected(error_info{error_code::file_not_found, "file not found"});
    }
    return detail::deserialize_impl(value, **content, formatter, opts);
}

template <bool SortKeys, typename T, typename F>
result_t<> save_file_impl(const T& value, const std::filesystem::path& path, F& formatter, const serialization_options& opts) {
    auto content = detail::serialize_impl<SortKeys>(value, formatter, opts);
    if (!content) return std::unexpected(std::move(content.error()));
    return file_utils::write_file(path, *content);
}

} // namespace sculk::reflection::json::detail
