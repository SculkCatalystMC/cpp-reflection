// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/properties/detail/conversion.hpp"
#include "sculk/reflection/result.hpp"
#include "sculk/reflection/utils/file_utils.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::properties::detail {

template <typename T, typename F>
result_t<> deserialize_impl(T& value, std::string_view input, F& formatter, const deserialization_options& opts) {
    auto doc = parse_document(input);
    if (!doc) return std::unexpected(error_info{error_code::parse_error, doc.error()});
    auto result = detail::read_object(value, *doc, opts, formatter);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    return {};
}

template <typename T, typename F>
result_t<T> parse_impl(std::string_view input, F& formatter, const deserialization_options& opts) {
    T value{};
    if (auto result = detail::deserialize_impl(value, input, formatter, opts); !result) return std::unexpected(std::move(result.error()));
    return value;
}

template <typename T, typename F>
result_t<std::string> serialize_impl(const T& value, F& formatter, const serialization_options& opts) {
    document doc;
    if (auto result = detail::write_object(value, doc, opts, formatter); !result)
        return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::serialization_error));
    return dump(doc, opts.ignore_comments);
}

template <typename T, typename F>
result_t<> serialize_impl(const T& value, std::string& output, F& formatter, const serialization_options& opts) {
    auto result = detail::serialize_impl(value, formatter, opts);
    if (!result) return std::unexpected(result.error());
    output = std::move(*result);
    return {};
}

template <typename T, typename F>
result_t<> load_file_impl(T& value, const std::filesystem::path& path, F& formatter, const deserialization_options& opts) {
    auto content = file_utils::read_file(path);
    if (!content || !*content) {
        error_info error = content ? error_info{error_code::file_not_found, "file not found"} : content.error();
        return std::unexpected(std::move(error));
    }
    return detail::deserialize_impl(value, **content, formatter, opts);
}

template <typename T, typename F>
result_t<> save_file_impl(const T& value, const std::filesystem::path& path, F& formatter, const serialization_options& opts) {
    document doc;
    if (auto written = detail::write_object(value, doc, opts, formatter); !written) return std::unexpected(std::move(written.error()));
    if (opts.keep_extra_comments && !opts.ignore_comments) {
        auto content = file_utils::read_file(path);
        if (!content) return std::unexpected(content.error());
        if (*content) {
            auto parsed = parse_document(**content);
            if (!parsed) return std::unexpected(error_info{error_code::parse_error, parsed.error()});
            for (auto& item : doc.entries)
                if (auto* existing = find(*parsed, item.key)) item.prefix = std::move(existing->prefix);
            doc.trailing = std::move(parsed->trailing);
        }
    }
    return file_utils::write_file(path, dump(doc, opts.ignore_comments));
}

} // namespace sculk::reflection::properties::detail
