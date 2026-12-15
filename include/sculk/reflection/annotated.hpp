// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "sculk/reflection/fixed_string.hpp"
#include <format>
#include <vector>

namespace sculk::reflection {

// Wrapper conversions intentionally preserve the underlying value's implicit conversions.
// NOLINTBEGIN(google-explicit-constructor)
/**
 * @brief Wrap a value with mutable JSONC comments.
 * @tparam T Stored value type.
 * @tparam Comments Initial comment strings.
 */
template <typename T, fixed_string... Comments>
class annotated {
public:
    using value_type = T;

    /// @brief Default-construct the stored value and initialize the comments.
    [[nodiscard]] constexpr annotated() = default;

    /// @brief Construct from a value implicitly convertible to T.
    /// @param value Source value.
    template <typename U>
        requires(std::convertible_to<U, T>)
    [[nodiscard]] constexpr annotated(U&& value) : storage_(static_cast<T>(std::forward<U>(value))) {}

    /// @brief Construct T from a compatible non-convertible source.
    /// @param value Source value.
    template <typename U>
        requires(!std::convertible_to<U, T> && std::is_constructible_v<T, U>)
    [[nodiscard]] constexpr annotated(U&& value) : storage_(std::forward<U>(value)) {}

    /// @brief Construct a stored string from a null-terminated character array.
    /// @param str Source string.
    template <size_t N>
        requires(std::is_same_v<T, std::string>)
    [[nodiscard]] constexpr annotated(const char (&str)[N]) : storage_(std::string(str)) {}

    /// @brief Construct the stored value from an initializer list.
    /// @param init Initializer elements.
    template <typename U>
        requires std::is_constructible_v<T, std::initializer_list<U>>
    [[nodiscard]] constexpr annotated(std::initializer_list<U> init) : storage_(init) {}

    /// @brief Move a value into the wrapper.
    /// @param value Source value.
    constexpr annotated(T&& value) : storage_(std::move(value)) {}

    /// @brief Copy a value into the wrapper.
    /// @param value Source value.
    constexpr annotated(const T& value) : storage_(value) {}

    /// @brief Copy-assign the value without changing comments.
    /// @param value New stored value.
    /// @return This wrapper.
    constexpr annotated& operator=(const T& value) {
        storage_ = value;
        return *this;
    }

    /// @brief Move-assign the value without changing comments.
    /// @param value New stored value.
    /// @return This wrapper.
    constexpr annotated& operator=(T&& value) {
        storage_ = std::move(value);
        return *this;
    }

    /// @return Mutable reference to the stored value.
    [[nodiscard]] constexpr T& storage() noexcept { return storage_; }
    /// @return Const reference to the stored value.
    [[nodiscard]] constexpr const T& storage() const noexcept { return storage_; }

    /// @return Mutable reference to the stored value.
    [[nodiscard]] constexpr T& operator*() noexcept { return storage_; }
    /// @return Const reference to the stored value.
    [[nodiscard]] constexpr const T& operator*() const noexcept { return storage_; }

    /// @return Pointer to the stored value.
    [[nodiscard]] constexpr T* operator->() noexcept { return &storage_; }
    /// @return Pointer to the const stored value.
    [[nodiscard]] constexpr T const* operator->() const noexcept { return &storage_; }

    /// @return Const reference to the stored value.
    [[nodiscard]] constexpr operator const T&() const noexcept { return storage_; }
    /// @return Mutable reference to the stored value.
    [[nodiscard]] constexpr operator T&() noexcept { return storage_; }

    /// @brief Convert the stored value to a distinct compatible type.
    /// @tparam U Destination type.
    /// @return Converted value; exceptions from the conversion propagate.
    template <typename U>
        requires(std::convertible_to<T, U> && !std::is_same_v<T, U>)
    [[nodiscard]] constexpr operator U() const noexcept(noexcept(static_cast<U>(storage_))) {
        return static_cast<U>(storage_);
    }

    /// @brief Convert to a const reference to the stored type.
    /// @tparam U Stored type.
    /// @return Const reference to the stored value.
    template <typename U>
        requires(std::is_same_v<T, U>)
    [[nodiscard]] constexpr operator const U&() const noexcept {
        return storage_;
    }

    /// @brief Convert to a mutable reference to the stored type.
    /// @tparam U Stored type.
    /// @return Mutable reference to the stored value.
    template <typename U>
        requires(std::is_same_v<T, U>)
    [[nodiscard]] constexpr operator U&() noexcept {
        return storage_;
    }

    /// @return Whether at least one comment is stored.
    [[nodiscard]] constexpr bool has_comments() const noexcept { return !comments_.empty(); }

    /// @return Mutable reference to the comment list.
    [[nodiscard]] constexpr std::vector<std::string>& get_comments() noexcept { return comments_; }
    /// @return Const reference to the comment list.
    [[nodiscard]] constexpr const std::vector<std::string>& get_comments() const noexcept { return comments_; }

    /// @brief Append a comment; allocation exceptions propagate.
    /// @param comment Comment text.
    constexpr void add_comment(std::string_view comment) { comments_.emplace_back(comment); }

    /// @brief Replace all comments.
    /// @param comments New comment list.
    constexpr void set_comments(const std::vector<std::string>& comments) { comments_ = comments; }

    /// @brief Replace a comment; an out-of-range index has no effect.
    /// @param index Zero-based comment index.
    /// @param newComment Replacement text.
    constexpr void set_comment(size_t index, std::string_view newComment) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- index is checked.
        if (index < comments_.size()) { comments_[index] = newComment; }
    }

    /// @brief Remove a comment; an out-of-range index has no effect.
    /// @param index Zero-based comment index.
    constexpr void remove_comment(size_t index) {
        if (index < comments_.size()) { comments_.erase(comments_.begin() + static_cast<std::vector<std::string>::difference_type>(index)); }
    }

    /// @brief Remove all stored comments.
    constexpr void clear_comments() { comments_.clear(); }

    /// @brief Write the stored value to a stream without comments.
    /// @param os Destination stream.
    /// @param annotated Wrapper to print.
    /// @return The destination stream.
    friend std::ostream& operator<<(std::ostream& os, const annotated& annotated) { return os << annotated.storage(); }

private:
    T                        storage_{};
    std::vector<std::string> comments_{Comments.str()...};
};
// NOLINTEND(google-explicit-constructor)

} // namespace sculk::reflection

template <typename T, sculk::reflection::fixed_string... Comments>
// NOLINTNEXTLINE(cert-dcl58-cpp) -- formatter specialization for a program-defined type.
struct std::formatter<sculk::reflection::annotated<T, Comments...>> : std::formatter<T> {
    /// @brief Format the stored value using the underlying type's formatter.
    /// @param annotated Wrapper to format.
    /// @param ctx Output format context.
    /// @return The resulting output iterator.
    template <typename FormatContext>
    auto format(const sculk::reflection::annotated<T, Comments...>& annotated, FormatContext& ctx) const {
        return formatter<T>::format(annotated.storage(), ctx);
    }
};

#if __has_include(<fmt/format.h>)
#include <fmt/format.h>
template <typename T, sculk::reflection::fixed_string... Comments>
struct fmt::formatter<sculk::reflection::annotated<T, Comments...>> : fmt::formatter<T> {
    /// @brief Format the stored value using the underlying fmt formatter.
    /// @param annotated Wrapper to format.
    /// @param ctx Output format context.
    /// @return The resulting output iterator.
    template <typename FormatContext>
    auto format(const sculk::reflection::annotated<T, Comments...>& annotated, FormatContext& ctx) const {
        return formatter<T>::format(annotated.storage(), ctx);
    }
};
#endif