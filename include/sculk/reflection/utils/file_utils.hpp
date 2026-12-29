// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/result.hpp"

#include <atomic>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

namespace sculk::reflection::file_utils {

/**
 * @brief Read an entire file as binary bytes.
 * @param path File path to inspect and read.
 * @return File contents, an empty optional if the file does not exist, or a
 * structured file_read_failed error if the path cannot be inspected or read.
 * @note Allocation and filesystem exceptions not represented by error codes propagate.
 */
inline result_t<std::optional<std::string>> read_file(const std::filesystem::path& path) {
    std::error_code ec{};
    const bool      exists = std::filesystem::exists(path, ec);
    if (ec) { return std::unexpected(error_info{error_code::file_read_failed, "cannot inspect file: " + ec.message()}); }
    if (!exists) { return std::optional<std::string>{}; }

    auto file = std::ifstream(path, std::ios_base::in | std::ios_base::binary);
    if (!file.is_open()) { return std::unexpected(error_info{error_code::file_read_failed, "cannot open file for reading"}); }

    std::string content;
    char        buffer[8192];
    while (file.read(buffer, sizeof(buffer))) { content.append(buffer, sizeof(buffer)); }
    content.append(buffer, static_cast<std::size_t>(file.gcount()));
    if (file.bad() || !file.eof()) { return std::unexpected(error_info{error_code::file_read_failed, "cannot read file"}); }
    return std::optional<std::string>{std::move(content)};
}

/**
 * @brief Write bytes through a temporary directory alongside the destination.
 * @param path Destination file; missing parent directories are created.
 * @param content Complete byte sequence to write.
 * @return Success, or a structured file_write_failed error for directory
 * creation, writing, replacement or temporary-file cleanup failure.
 * @note Replacement depends on platform filesystem rename semantics. A cleanup
 * error can be reported after the destination has already been replaced.
 */
inline result_t<void> write_file(const std::filesystem::path& path, std::string_view content) {
    std::error_code ec{};
    const auto      parent = path.parent_path();
    if (!parent.empty() && !std::filesystem::exists(parent, ec)) {
        if (ec) { return std::unexpected(error_info{error_code::file_write_failed, "cannot inspect directory: " + ec.message()}); }
        std::filesystem::create_directories(parent, ec);
        if (ec) { return std::unexpected(error_info{error_code::file_write_failed, "cannot create directory: " + ec.message()}); }
    } else if (ec) {
        return std::unexpected(error_info{error_code::file_write_failed, "cannot inspect directory: " + ec.message()});
    }

    static std::atomic<std::uint64_t> sequence{0};
    std::filesystem::path             temporary_directory;
    const auto                        temporary_parent = parent.empty() ? std::filesystem::path{"."} : parent;
    for (unsigned attempt = 0; attempt < 128; ++attempt) {
        temporary_directory = temporary_parent / (".reflection-tmp-" + std::to_string(sequence.fetch_add(1, std::memory_order_relaxed)));
        if (std::filesystem::create_directory(temporary_directory, ec)) { break; }
        if (ec) { return std::unexpected(error_info{error_code::file_write_failed, "cannot create temporary directory: " + ec.message()}); }
        temporary_directory.clear();
    }
    if (temporary_directory.empty()) { return std::unexpected(error_info{error_code::file_write_failed, "cannot allocate a temporary file name"}); }
    const auto temporary_file = temporary_directory / "content";
    auto       cleanup        = [&]() -> std::string {
        std::error_code file_error;
        std::error_code directory_error;
        std::filesystem::remove(temporary_file, file_error);
        std::filesystem::remove(temporary_directory, directory_error);
        if (file_error) { return "; cannot remove temporary file: " + file_error.message(); }
        if (directory_error) { return "; cannot remove temporary directory: " + directory_error.message(); }
        return {};
    };

    std::string error;
    {
        auto file = std::ofstream(temporary_file, std::ios_base::out | std::ios_base::binary | std::ios_base::trunc);
        if (!file.is_open()) {
            error = "cannot open temporary file for writing";
        } else {
            file << content;
            file.flush();
            if (!file) { error = "cannot write temporary file"; }
            file.close();
            if (!file && error.empty()) { error = "cannot close temporary file"; }
        }
    }
    if (error.empty()) {
        std::filesystem::rename(temporary_file, path, ec);
        if (ec) { error = "cannot replace file: " + ec.message(); }
    }
    auto cleanup_error = cleanup();
    if (!error.empty()) { return std::unexpected(error_info{error_code::file_write_failed, error + cleanup_error}); }
    if (!cleanup_error.empty()) { return std::unexpected(error_info{error_code::file_write_failed, cleanup_error.substr(2)}); }
    return {};
}

} // namespace sculk::reflection::file_utils
