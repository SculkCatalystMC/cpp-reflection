// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include <cstdint>
#include <expected>
#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sculk::reflection {

/** @brief Stable cross-format classifications for reflection errors. */
enum class error_code : std::uint16_t {
    unknown             = 0x0000,
    file_not_found      = 0x1001,
    file_read_failed    = 0x1002,
    file_write_failed   = 0x1003,
    parse_error         = 0x2001,
    type_mismatch       = 0x3001,
    value_out_of_range  = 0x3002,
    missing_field       = 0x3003,
    unknown_field       = 0x3004,
    duplicate_key       = 0x3005,
    unsupported_type    = 0x3006,
    invalid_value       = 0x3007,
    conversion_error    = 0x3008,
    serialization_error = 0x4001,
    comment_merge_error = 0x4002
};

/** @brief One failure; path is an RFC 6901 JSON Pointer, empty at the root. */
struct error_detail {
    error_code  code;
    std::string path;
    std::string message;
};

class error_info {
public:
    error_info(error_code code, std::string message)
    : code_(code),
      message_(std::move(message)),
      details_{
          {code, {}, message_}
    } {}
    error_info(std::string message) : error_info(error_code::unknown, std::move(message)) {} // NOLINT(google-explicit-constructor)
    error_info(const char* message) : error_info(std::string(message)) {}                    // NOLINT(google-explicit-constructor)

    [[nodiscard]] error_code code() const noexcept { return code_; }

    [[nodiscard]] std::string_view message() const noexcept { return message_; }

    [[nodiscard]] std::span<const error_detail> details() const noexcept { return details_; }

    void append(error_info error) {
        details_.insert(details_.end(), std::make_move_iterator(error.details_.begin()), std::make_move_iterator(error.details_.end()));
        code_ = error_code::conversion_error;
        rebuild_message();
    }

    void prepend_path(std::string_view segment) {
        std::string prefix = "/";
        for (char ch : segment) {
            if (ch == '~') prefix += "~0";
            else if (ch == '/') prefix += "~1";
            else prefix += ch;
        }
        for (auto& detail : details_) detail.path.insert(0, prefix);
        rebuild_message();
    }

    void set_fallback_code(error_code fallback) noexcept {
        if (code_ == error_code::unknown) code_ = fallback;
        for (auto& detail : details_)
            if (detail.code == error_code::unknown) detail.code = fallback;
    }

private:
    void rebuild_message() {
        message_.clear();
        for (const auto& detail : details_) {
            if (!message_.empty()) message_ += '\n';
            if (!detail.path.empty()) {
                message_ += detail.path;
                message_ += ": ";
            }
            message_ += detail.message;
        }
    }

    error_code                code_;
    std::string               message_;
    std::vector<error_detail> details_;
};

namespace detail {

inline error_info with_fallback_code(error_info error, error_code fallback) {
    error.set_fallback_code(fallback);
    return error;
}

inline error_info at_path(error_info error, std::string_view segment) {
    error.prepend_path(segment);
    return error;
}

inline error_info at_index(error_info error, std::size_t index) { return at_path(std::move(error), std::to_string(index)); }

} // namespace detail

template <typename T = void>
using result_t = std::expected<T, error_info>;

} // namespace sculk::reflection

namespace std {

template <>
struct formatter<sculk::reflection::error_info, char> : formatter<string_view, char> {
    auto format(const sculk::reflection::error_info& error, format_context& context) const {
        return formatter<string_view, char>::format(error.message(), context);
    }
};

} // namespace std
