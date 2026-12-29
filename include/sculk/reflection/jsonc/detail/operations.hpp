// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/jsonc/detail/comment_merge.hpp"
#include "sculk/reflection/jsonc/detail/deserialization.hpp"
#include "sculk/reflection/jsonc/detail/serialization.hpp"
#include "sculk/reflection/result.hpp"
#include "sculk/reflection/utils/file_utils.hpp"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace sculk::reflection::jsonc::detail {

template <bool SortKeys, bool AllowComments, typename T, typename F>
result_t<basic_jsonc<!SortKeys, AllowComments>> serialize_document_impl(const T& t, F& key_formatter, const serialization_options& options) {
    auto result = detail::serialize_value<!SortKeys, AllowComments>(t, options, key_formatter);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::serialization_error));
    return result;
}

template <bool SortKeys, bool AllowComments, typename T, typename F>
result_t<std::string> serialize_impl(const T& t, F& key_formatter, const serialization_options& options) {
    auto document = detail::serialize_document_impl<SortKeys, AllowComments>(t, key_formatter, options);
    if (!document)
        return std::unexpected(reflection::detail::with_fallback_code(document.error(), error_code::serialization_error));
    auto text = document->dump(options.indent, options.ensure_ascii, options.ignore_comments, options.multi_line_comments_format);
    if (!text) return std::unexpected(error_info{error_code::serialization_error, text.error().message()});
    return *text;
}

template <bool SortKeys, bool AllowComments, typename T, typename F>
result_t<> serialize_impl(const T& t, std::string& output, F& key_formatter, const serialization_options& options) {
    auto text = detail::serialize_impl<SortKeys, AllowComments>(t, key_formatter, options);
    if (!text) return std::unexpected(text.error());
    output = std::move(*text);
    return {};
}

template <bool SortKeys, bool AllowComments, typename T, typename F>
result_t<> deserialize_impl(T& t, std::string_view input, F& key_formatter, const deserialization_options& options) {
    auto document =
        basic_jsonc<!SortKeys, AllowComments>::parse_full(input, options.allow_trailing_comma, options.ignore_comments, options.float_keep_precision);
    if (!document) return std::unexpected(error_info{error_code::parse_error, document.error().message()});
    auto result = detail::deserialize_value(t, *document, options, key_formatter);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    return {};
}

template <typename T, bool SortKeys, bool AllowComments, typename F>
result_t<T> parse_impl(std::string_view input, F& key_formatter, const deserialization_options& options) {
    T value{};
    if (auto result = detail::deserialize_impl<SortKeys, AllowComments>(value, input, key_formatter, options); !result)
        return std::unexpected(result.error());
    return value;
}

template <bool SortKeys, bool AllowComments, typename T, typename F>
result_t<> load_file_impl(
    T& t,
    const std::filesystem::path& path,
    F& key_formatter,
    const deserialization_options& options
) {
    auto content = file_utils::read_file(path);
    if (!content) return std::unexpected(content.error());
    if (!*content) {
        return std::unexpected(error_info{error_code::file_not_found, "file not found"});
    }
    auto document = basic_jsonc<!SortKeys, AllowComments>::parse_full(
        **content, options.allow_trailing_comma, options.ignore_comments, options.float_keep_precision
    );
    if (!document) return std::unexpected(error_info{error_code::parse_error, document.error().message()});
    auto result = detail::deserialize_value(t, *document, options, key_formatter);
    if (!result) return std::unexpected(reflection::detail::with_fallback_code(result.error(), error_code::conversion_error));
    return {};
}

template <bool SortKeys, bool AllowComments, typename T, typename F>
result_t<> save_file_impl(
    const T&                       t,
    const std::filesystem::path&   path,
    F&                             key_formatter,
    const serialization_options&   options
) {
    auto result = [&]() -> result_t<> {
        auto res = detail::serialize_value<!SortKeys, AllowComments>(t, options, key_formatter);
        if (!res) { return std::unexpected(error_info{error_code::serialization_error, res.error()}); }
        if constexpr (AllowComments) {
            if (options.keep_extra_comments && !options.ignore_comments) {
                auto content = file_utils::read_file(path);
                if (!content) { return std::unexpected(content.error()); }
                if (*content) {
                    constexpr deserialization_options input_options{};
                    if (auto data = basic_jsonc<!SortKeys, AllowComments>::parse_full(
                            **content,
                            input_options.allow_trailing_comma,
                            input_options.ignore_comments,
                            input_options.float_keep_precision
                        )) {
                        if (auto cleared = detail::clear_existing_comment_state(*res, *data); !cleared)
                            return std::unexpected(error_info{error_code::comment_merge_error, cleared.error()});
                        data->move_comments_to_before();
                        res->merge_comments(*data);
                        if (auto merged = detail::merge_sequence_comments(*res, *data); !merged)
                            return std::unexpected(error_info{error_code::comment_merge_error, merged.error()});
                    } else {
                        return std::unexpected(error_info{error_code::parse_error, data.error().message()});
                    }
                }
            }
        }
        auto file = res->dump(options.indent, options.ensure_ascii, options.ignore_comments, options.multi_line_comments_format);
        if (!file) { return std::unexpected(error_info{error_code::serialization_error, file.error().message()}); }
        return file_utils::write_file(path, *file);
    }();
    return result;
}

} // namespace sculk::reflection::jsonc::detail
