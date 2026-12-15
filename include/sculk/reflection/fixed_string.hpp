// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <string>
#include <string_view>

namespace sculk::reflection {

// Implicit construction allows string literals as non-type template arguments.
// NOLINTBEGIN(google-explicit-constructor)
/// @brief Fixed-length character storage usable as a compile-time template argument.
/// @tparam N Number of characters excluding the trailing null.
template <size_t N>
struct fixed_string {
    /// @brief Initialize all characters, including the terminator, to zero.
    [[nodiscard]] consteval fixed_string() = default;
    /// @brief Construct from a view whose length must equal N.
    /// @param str Source characters; a different length prevents constant evaluation.
    [[nodiscard]] consteval fixed_string(std::string_view str) {
        if (str.size() != N) { std::abort(); }
        std::copy_n(str.data(), N, buffer_.data());
    }
    /// @brief Copy N characters from a pointer at compile time.
    /// @param str Pointer to at least N readable characters.
    [[nodiscard]] consteval fixed_string(char const* str) { std::copy_n(str, N, buffer_.data()); }

    /// @return Pointer to the character buffer, whose final slot is initially null.
    [[nodiscard]] constexpr operator const char*() const noexcept { return buffer_.data(); }
    /// @return A view of all N characters, including embedded nulls.
    [[nodiscard]] constexpr operator std::string_view() const noexcept { return view(); }
    /// @return An owning copy of all N characters.
    [[nodiscard]] constexpr operator std::string() const { return str(); }

    /// @return Pointer to the character buffer, whose final slot is initially null.
    [[nodiscard]] constexpr const char* c_str() const noexcept { return buffer_.data(); }
    /// @return A view of all N characters, including embedded nulls.
    [[nodiscard]] constexpr std::string_view view() const noexcept {
        if constexpr (N == 0) return {};
        else return {buffer_.data(), N};
    }
    /// @return An owning copy of all N characters.
    [[nodiscard]] constexpr std::string str() const { return std::string(view()); }
    /// @return The number of stored characters excluding the terminator.
    [[nodiscard]] constexpr size_t size() const noexcept { return N; }
    /// @return Whether the stored character count is zero.
    [[nodiscard]] constexpr bool empty() const noexcept { return N == 0; }

    /// @brief Access a character without bounds checking.
    /// @param index Index into the N+1 character buffer.
    /// @return Const reference to the character.
    [[nodiscard]] constexpr const char& operator[](size_t index) const noexcept { return buffer_[index]; }
    /// @brief Access a character without bounds checking.
    /// @param index Index into the N+1 character buffer.
    /// @return Mutable reference to the character.
    [[nodiscard]] constexpr char& operator[](size_t index) noexcept { return buffer_[index]; }

    /// @brief Concatenate two fixed strings at compile time.
    /// @tparam Y Length of the right-hand string.
    /// @param other Right-hand string.
    /// @return A fixed string containing both sequences.
    template <size_t Y>
    consteval auto operator+(const fixed_string<Y>& other) {
        fixed_string<N + Y> result{};
        std::copy_n(buffer_.data(), N, result.buffer_.data());
        // N is within the N + Y + 1 element destination buffer.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-pointer-arithmetic)
        std::copy_n(other.buffer_.data(), Y, N + result.buffer_.data());
        return result;
    }

    /// @brief Write all N characters to a stream.
    /// @param os Destination stream.
    /// @param str String to print.
    /// @return The destination stream.
    friend std::ostream& operator<<(std::ostream& os, const fixed_string& str) { return os << str.view(); }

    std::array<char, N + 1> buffer_{};
};
// NOLINTEND(google-explicit-constructor)

template <size_t N>
fixed_string(char const (&)[N]) -> fixed_string<N - 1>;

} // namespace sculk::reflection

template <size_t N>
// NOLINTNEXTLINE(cert-dcl58-cpp) -- formatter specialization for a program-defined type.
struct std::formatter<sculk::reflection::fixed_string<N>> : std::formatter<std::string_view> {
    /// @brief Format the fixed string as a string view.
    /// @param str String to format.
    /// @param ctx Output format context.
    /// @return The resulting output iterator.
    template <typename FormatContext>
    auto format(const sculk::reflection::fixed_string<N>& str, FormatContext& ctx) const {
        return formatter<std::string_view>::format(str.view(), ctx);
    }
};

#if __has_include(<fmt/format.h>)
#include <fmt/format.h>
template <size_t N>
struct fmt::formatter<sculk::reflection::fixed_string<N>> : fmt::formatter<std::string_view> {
    /// @brief Format the fixed string as a string view with fmt.
    /// @param str String to format.
    /// @param ctx Output format context.
    /// @return The resulting output iterator.
    template <typename FormatContext>
    auto format(const sculk::reflection::fixed_string<N>& str, FormatContext& ctx) const {
        return formatter<std::string_view>::format(str.view(), ctx);
    }
};
#endif