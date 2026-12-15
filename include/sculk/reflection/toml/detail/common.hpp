// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once

#include "sculk/reflection/annotated.hpp"
#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/detail/utf8.hpp"
#include "sculk/reflection/detail/yaml_toml_adapters.hpp"
#include "sculk/reflection/dispatcher.hpp"
#include "sculk/reflection/ranged.hpp"
#include "sculk/reflection/toml/options.hpp"
#include "sculk/reflection/utils/string_utils.hpp"

#include <toml11/parser.hpp>
#include <toml11/serializer.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sculk::reflection::toml {

/// Specialize with matching to_/from_ functions for boolean, signed, unsigned,
/// float, string, object, array, any_number or value. The from_ function returns
/// optional<T>; object, array and value use supported C++ representation types.
/// If several categories are provided, the first in the order above is used.
/// Custom conversion precedes wrappers; native scalar and date types keep their normal conversion.
/// String functions also customize table keys. Key collisions are errors.
/// any_number uses JSON-style decimal syntax and TOML int64/double values;
/// original spelling and precision beyond those types cannot be preserved.
template <typename T>
struct serializer {};

} // namespace sculk::reflection::toml

namespace sculk::reflection::toml::detail {

namespace traits    = reflection::detail::adapters;
namespace extended  = reflection::detail::yaml_toml_adapters;
namespace aggregate = reflection::detail::aggregate::detail;
using node          = ::toml::value;
using reflection::detail::valid_utf8;

template <typename T>
constexpr bool fits_cpp_integer(std::int64_t value) {
    constexpr int digits = std::numeric_limits<T>::digits;
    if constexpr (std::is_signed_v<T>) {
        if constexpr (digits < std::numeric_limits<std::int64_t>::digits)
            return value >= static_cast<std::int64_t>(std::numeric_limits<T>::lowest())
                && value <= static_cast<std::int64_t>(std::numeric_limits<T>::max());
        else return true;
    } else {
        if (value < 0) return false;
        if constexpr (digits < std::numeric_limits<std::int64_t>::digits) return value <= static_cast<std::int64_t>(std::numeric_limits<T>::max());
        else return true;
    }
}

template <typename T>
constexpr bool fits_toml_integer(T value) {
    constexpr int digits = std::numeric_limits<T>::digits;
    if constexpr (std::is_signed_v<T>) {
        if constexpr (digits > std::numeric_limits<std::int64_t>::digits)
            return value >= static_cast<T>(std::numeric_limits<std::int64_t>::lowest())
                && value <= static_cast<T>(std::numeric_limits<std::int64_t>::max());
        else return true;
    } else if constexpr (digits >= std::numeric_limits<std::int64_t>::digits) {
        return value <= static_cast<T>(std::numeric_limits<std::int64_t>::max());
    } else return true;
}

template <typename T>
struct annotated_traits : std::false_type {};
template <typename T, fixed_string... C>
struct annotated_traits<annotated<T, C...>> : std::true_type {};
template <typename T>
struct ranged_traits : std::false_type {};
template <typename T, fixed_number<T> Min, fixed_number<T> Max>
struct ranged_traits<ranged<T, Min, Max>> : std::true_type {};
template <typename T>
struct dispatcher_traits : std::false_type {};
template <typename T, concepts::is_dispatcher_listener<T> L, bool CallInit>
struct dispatcher_traits<dispatcher<T, L, CallInit>> : std::true_type {};

template <typename T>
inline constexpr bool has_custom =
    !std::is_arithmetic_v<T> && !std::same_as<T, std::string> && !std::same_as<T, std::nullptr_t> && !std::same_as<T, std::monostate>
    && !std::same_as<T, ::toml::local_date> && !std::same_as<T, ::toml::local_time> && !std::same_as<T, ::toml::local_datetime>
    && !std::same_as<T, ::toml::offset_datetime> && !std::same_as<extended::representation_t<serializer, T>, void>;

template <typename T>
consteval bool accepts_absent() {
    using V = std::remove_cvref_t<T>;
    if constexpr (has_custom<V>) return false;
    else if constexpr (traits::renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value)
        return accepts_absent<decltype(std::declval<V&>().storage())>();
    else return traits::optional_traits<V>::value || traits::variant_traits<V>::has_monostate;
}

template <typename T>
void reset_absent(T& value) {
    using V = std::remove_cvref_t<T>;
    if constexpr (traits::renamed_traits<V>::value || annotated_traits<V>::value || dispatcher_traits<V>::value) reset_absent(value.storage());
    else if constexpr (traits::optional_traits<V>::value) value.reset();
    else if constexpr (traits::variant_traits<V>::has_monostate) traits::set_monostate(value);
}

inline std::expected<node, std::string> parse_document(std::string_view input) {
    if (!valid_utf8(input)) return std::unexpected("TOML input contains invalid UTF-8");
    auto parsed = ::toml::try_parse_str(std::string(input), ::toml::spec::v(1, 0, 0));
    if (parsed.is_err()) {
        std::string errors;
        for (const auto& error : parsed.unwrap_err()) {
            if (!errors.empty()) errors += '\n';
            errors += ::toml::format_error(error);
        }
        return std::unexpected(std::move(errors));
    }
    return std::move(parsed.unwrap());
}

inline bool same_tree(const node& left, const node& right) {
    if (left.type() != right.type()) return false;
    if (left.is_boolean()) return left.as_boolean(std::nothrow) == right.as_boolean(std::nothrow);
    if (left.is_integer()) return left.as_integer(std::nothrow) == right.as_integer(std::nothrow);
    if (left.is_floating()) {
        const auto a = left.as_floating(std::nothrow), b = right.as_floating(std::nothrow);
        if (std::isnan(a) && std::isnan(b)) return std::signbit(a) == std::signbit(b);
        return a == b && (a != 0 || std::signbit(a) == std::signbit(b));
    }
    if (left.is_string()) return left.as_string(std::nothrow) == right.as_string(std::nothrow);
    if (left.is_local_date()) return left.as_local_date(std::nothrow) == right.as_local_date(std::nothrow);
    if (left.is_local_time()) return left.as_local_time(std::nothrow) == right.as_local_time(std::nothrow);
    if (left.is_local_datetime()) return left.as_local_datetime(std::nothrow) == right.as_local_datetime(std::nothrow);
    if (left.is_offset_datetime()) return left.as_offset_datetime(std::nothrow) == right.as_offset_datetime(std::nothrow);
    if (left.is_array()) {
        const auto& a = left.as_array(std::nothrow);
        const auto& b = right.as_array(std::nothrow);
        if (a.size() != b.size()) return false;
        for (std::size_t i = 0; i < a.size(); ++i)
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- sizes match and i is bounded.
            if (!same_tree(a[i], b[i])) return false;
        return true;
    }
    if (left.is_table()) {
        const auto& a = left.as_table(std::nothrow);
        const auto& b = right.as_table(std::nothrow);
        if (a.size() != b.size()) return false;
        return std::ranges::all_of(a, [&](const auto& entry) {
            const auto& [key, value] = entry;
            const auto found         = b.find(key);
            return found != b.end() && same_tree(value, found->second);
        });
    }
    return left.is_empty();
}

inline std::map<std::string, std::size_t> comment_counts(std::string_view input, std::vector<std::size_t>* positions = nullptr) {
    std::map<std::string, std::size_t> result;
    char                               quote     = 0;
    bool                               multiline = false;
    // The loop bounds and explicit lookahead checks protect every subscript.
    // NOLINTBEGIN(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    for (std::size_t i = 0; i < input.size(); ++i) {
        const char ch = input[i];
        if (quote) {
            if (quote == '"' && ch == '\\') {
                if (i + 1 < input.size()) ++i;
            } else if (ch == quote) {
                if (!multiline) quote = 0;
                else if (i + 2 < input.size() && input[i + 1] == quote && input[i + 2] == quote) {
                    i += 3;
                    while (i < input.size() && input[i] == quote) ++i;
                    --i;
                    quote     = 0;
                    multiline = false;
                }
            }
        } else if (ch == '"' || ch == '\'') {
            quote     = ch;
            multiline = i + 2 < input.size() && input[i + 1] == ch && input[i + 2] == ch;
            if (multiline) i += 2;
        } else if (ch == '#') {
            if (positions) positions->push_back(i);
            auto end = input.find_first_of("\r\n", i);
            if (end == std::string_view::npos) end = input.size();
            auto text = input.substr(i + 1, end - i - 1);
            while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
            while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) text.remove_suffix(1);
            ++result[std::string(text)];
            i = end == input.size() ? end - 1 : end;
        }
    }
    // NOLINTEND(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
    return result;
}

inline bool same_comments(const node& expected, const node& actual) {
    std::map<std::string, std::size_t> before;
    std::map<std::string, std::size_t> after;
    for (const auto& comment : expected.comments()) {
        for (const auto& [text, count] : comment_counts(comment)) before[text] += count;
    }
    for (const auto& comment : actual.comments()) {
        for (const auto& [text, count] : comment_counts(comment)) after[text] += count;
    }
    for (const auto& [text, count] : before)
        if (after[text] < count) return false;
    if (expected.is_array()) {
        const auto& left  = expected.as_array(std::nothrow);
        const auto& right = actual.as_array(std::nothrow);
        // emit verifies equal tree structure before comparing comments.
        for (std::size_t i = 0; i < left.size(); ++i)
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            if (!same_comments(left[i], right[i])) return false;
    } else if (expected.is_table()) {
        const auto& right = actual.as_table(std::nothrow);
        for (const auto& [key, child] : expected.as_table(std::nothrow)) {
            const auto found = right.find(key);
            if (found == right.end() || !same_comments(child, found->second)) return false;
        }
    }
    return true;
}

} // namespace sculk::reflection::toml::detail
