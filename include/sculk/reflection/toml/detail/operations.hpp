// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"
#include "sculk/reflection/toml/detail/deserialization.hpp"
#include "sculk/reflection/toml/detail/rewrite.hpp"
#include "sculk/reflection/utils/file_utils.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::toml::detail {

template <typename T, typename F>
result_t<> deserialize_impl(T& value, std::string_view input, F& formatter, const deserialization_options& opts) {
    auto parsed = parse_document(input);
    if (!parsed) return std::unexpected(error_info{error_code::parse_error, parsed.error()});
    auto result = detail::read(value, *parsed, opts, formatter);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    return {};
}

template <typename T, typename F>
result_t<T> parse_impl(std::string_view input, F& formatter, const deserialization_options& opts) {
    T value{};
    if (auto result = detail::deserialize_impl(value, input, formatter, opts); !result) return std::unexpected(result.error());
    return value;
}

template <typename T, typename F>
result_t<std::string> serialize_impl(const T& value, F& formatter, const serialization_options& opts) {
    auto root = detail::write(value, opts, formatter);
    if (!root) return std::unexpected(reflection::detail::with_fallback_code(root.error(), error_code::serialization_error));
    auto output = detail::emit(*root);
    if (!output) return std::unexpected(error_info{error_code::serialization_error, output.error()});
    return output;
}

template <typename T, typename F>
result_t<> serialize_impl(const T& value, std::string& output, F& formatter, const serialization_options& opts) {
    auto text = detail::serialize_impl(value, formatter, opts);
    if (!text) return std::unexpected(text.error());
    output = std::move(*text);
    return {};
}

template <typename T, typename F>
result_t<> load_file_impl(T& value, const std::filesystem::path& path, F& formatter, const deserialization_options& opts) {
    auto content = file_utils::read_file(path);
    if (!content || !*content) {
        return std::unexpected(content ? error_info{error_code::file_not_found, "file not found"} : content.error());
    }
    return detail::deserialize_impl(value, **content, formatter, opts);
}

template <typename T, typename F>
result_t<> save_file_impl(const T& value, const std::filesystem::path& path, F& formatter, const serialization_options& opts) {
    auto result = [&]() -> result_t<> {
        auto root = detail::write(value, opts, formatter);
        if (!root)
            return std::unexpected(reflection::detail::with_fallback_code(root.error(), error_code::serialization_error));
        result_t<std::string> output;
        if (opts.keep_extra_comments && !opts.ignore_comments) {
            auto old = file_utils::read_file(path);
            if (!old) return std::unexpected(old.error());
            if (*old) {
                auto parsed = parse_document(**old);
                if (!parsed) return std::unexpected(error_info{error_code::parse_error, parsed.error()});
                output = detail::rewrite(**old, std::move(*root));
            }
            else output = detail::emit(*root);
        } else output = detail::emit(*root);
        if (!output)
            return std::unexpected(reflection::detail::with_fallback_code(output.error(), error_code::comment_merge_error));
        return file_utils::write_file(path, *output);
    }();
    return result;
}

} // namespace sculk::reflection::toml::detail
