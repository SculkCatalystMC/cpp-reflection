// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "sculk/reflection/detail/aggregate.hpp"
#include "sculk/reflection/jsonc/detail/concepts.hpp"
#include "sculk/reflection/jsonc/options.hpp"
#include <cmath>
#include <expected>
#include <functional>

namespace sculk::reflection::jsonc::detail {

template <bool O, bool A, typename T, typename F>
std::expected<basic_jsonc<O, A>, std::string> serialize_value(const T& t, const serialization_options& opts, F& formatter) {
    using J = basic_jsonc<O, A>;
    using V = std::remove_cvref_t<T>;
    static_assert(traits::serializer_conversion_count_v<V, O, A> <= 1, "JSONC serializer must define at most one conversion pair");
    if constexpr (std::same_as<V, std::monostate>) {
        return J(nullptr);
    } else if constexpr (reflection::concepts::is_arithmetic<V>) {
        if constexpr (std::is_floating_point_v<V>) {
            if (!std::isfinite(t)) { return std::unexpected("non-finite numbers cannot be serialized"); }
        }
        return J(t);
    } else if constexpr (concepts::is_jsonc_array<V>) {
        J result = J::array();
        for (const auto& value : t) {
            auto inserted = result.push_back(J(value));
            if (!inserted) { return std::unexpected(inserted.error().message()); }
        }
        return result;
    } else if constexpr (concepts::is_jsonc_object<V>) {
        J result = J::object();
        for (const auto& [key, value] : t) {
            // JSONC object access returns an expected and is checked below.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            auto entry = result[key];
            if (!entry) { return std::unexpected(entry.error().message()); }
            entry->get() = J(value);
        }
        return result;
    } else if constexpr (concepts::is_jsonc_variant<V>) {
        return J(t);
    } else if constexpr (traits::is_boolean_type_v<V, O, A>) {
        return J(static_cast<bool>(serializer<V>::to_boolean(t)));
    } else if constexpr (traits::is_signed_type_v<V, O, A>) {
        return J(static_cast<std::int64_t>(serializer<V>::to_signed(t)));
    } else if constexpr (traits::is_unsigned_type_v<V, O, A>) {
        return J(static_cast<std::uint64_t>(serializer<V>::to_unsigned(t)));
    } else if constexpr (traits::is_float_type_v<V, O, A>) {
        const auto value = static_cast<long double>(serializer<V>::to_float(t));
        if (!std::isfinite(value)) { return std::unexpected("non-finite numbers cannot be serialized"); }
        return J(value);
    } else if constexpr (traits::is_string_type_v<V, O, A>) {
        return J(static_cast<std::string>(serializer<V>::to_string(t)));
    } else if constexpr (traits::is_object_type_v<V, O, A>) {
        return J(static_cast<typename J::object_type>(serializer<V>::to_object(t)));
    } else if constexpr (traits::is_array_type_v<V, O, A>) {
        return J(static_cast<typename J::array_type>(serializer<V>::to_array(t)));
    } else if constexpr (traits::is_high_precision_type_v<V, O, A>) {
        auto value = J::from_any_number(static_cast<std::string>(serializer<V>::to_any_number(t)), true);
        if (!value) { return std::unexpected("invalid number from custom serializer"); }
        return std::move(*value);
    } else if constexpr (concepts::is_renamed<V> || concepts::is_dispatcher<V> || concepts::is_ranged<V>) {
        return serialize_value<O, A>(*t, opts, formatter);
    } else if constexpr (concepts::is_annotated<V>) {
        auto result = serialize_value<O, A>(*t, opts, formatter);
        if (!result) { return result; }
        if constexpr (A) {
            if (t.has_comments()) { result->set_before_comments(t.get_comments()); }
        }
        return result;
    } else if constexpr (concepts::is_optional<V>) {
        if (t) { return serialize_value<O, A>(*t, opts, formatter); }
        return J(nullptr);
    } else if constexpr (reflection::concepts::is_enum<V>) {
        if (opts.enum_cast_prefer_string) {
            if (auto name = string_utils::enum_to_str<V>(t)) { return J(*name); }
        }
        return J(std::to_underlying(t));
    } else if constexpr (concepts::is_variant<V>) {
        if (t.valueless_by_exception()) { return std::unexpected("variant has no value"); }
        return std::visit([&](const auto& value) { return serialize_value<O, A>(value, opts, formatter); }, t);
    } else if constexpr (concepts::is_string_convertible<V>) {
        return J(static_cast<std::string>(t));
    } else if constexpr (concepts::is_tuple_like<V>) {
        J                                result = J::array();
        std::expected<void, std::string> status;
        std::apply(
            [&](const auto&... values) {
                (
                    [&] {
                        if (!status) { return; }
                        auto value = serialize_value<O, A>(values, opts, formatter);
                        if (!value) {
                            status = std::unexpected(value.error());
                            return;
                        }
                        auto inserted = result.push_back(std::move(*value));
                        if (!inserted) { status = std::unexpected(inserted.error().message()); }
                    }(),
                    ...);
            },
            t
        );
        if (!status) { return std::unexpected(status.error()); }
        return result;
    } else if constexpr (concepts::is_array_like<V>) {
        J result = J::array();
        for (const auto& element : t) {
            auto value = serialize_value<O, A>(element, opts, formatter);
            if (!value) { return std::unexpected(value.error()); }
            auto inserted = result.push_back(std::move(*value));
            if (!inserted) { return std::unexpected(inserted.error().message()); }
        }
        return result;
    } else if constexpr (concepts::is_associative<V>) {
        using Key = typename V::key_type;
        static_assert(traits::serializer_conversion_count_v<Key, O, A> <= 1, "JSONC map key serializer must define at most one conversion pair");
        static_assert(
            traits::serializer_conversion_count_v<Key, O, A> > 1 || traits::is_stringifiable_type_v<Key, O, A>,
            "map keys must be convertible to strings"
        );
        J result = J::object();
        for (const auto& [key, element] : t) {
            auto value = serialize_value<O, A>(element, opts, formatter);
            if (!value) { return std::unexpected(value.error()); }
            if (value->is_null() && !opts.keep_null) { continue; }
            auto name   = type_to_string(key);
            auto exists = result.contains(name);
            if (!exists) { return std::unexpected(exists.error().message()); }
            if (*exists) { return std::unexpected(std::format("duplicate serialized key '{}'", name)); }
            // JSONC object access returns an expected and is checked below.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            auto entry = result[name];
            if (!entry) { return std::unexpected(entry.error().message()); }
            entry->get() = std::move(*value);
        }
        return result;
    } else if constexpr (concepts::is_aggregate<V>) {
        J                                result = J::object();
        std::expected<void, std::string> status;
        ::sculk::reflection::detail::aggregate::for_each_field_with_name(t, [&](std::string_view key, const auto& field) {
            if (!status) { return; }
            std::string name(std::invoke(formatter, key));
            if constexpr (traits::is_renamed_v<std::remove_cvref_t<decltype(field)>>) { name = field.view(); }
            auto value = serialize_value<O, A>(field, opts, formatter);
            if (!value) {
                status = std::unexpected(std::format("field '{}': {}", name, value.error()));
                return;
            }
            if (value->is_null() && !opts.keep_null) { return; }
            auto exists = result.contains(name);
            if (!exists) {
                status = std::unexpected(exists.error().message());
                return;
            }
            if (*exists) {
                status = std::unexpected(std::format("duplicate serialized field '{}'", name));
                return;
            }
            // JSONC object access returns an expected and is checked below.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            auto entry = result[name];
            if (!entry) {
                status = std::unexpected(entry.error().message());
                return;
            }
            entry->get() = std::move(*value);
            if constexpr (A) {
                if (entry->get().has_before_comments()) {
                    auto comments = result.set_key_before_comments(name, entry->get().before_comments());
                    if (!comments) {
                        status = std::unexpected(comments.error().message());
                        return;
                    }
                    if (!*comments) {
                        status = std::unexpected(std::format("missing field '{}' while setting comments", name));
                        return;
                    }
                    entry->get().clear_before_comments();
                }
            }
        });
        if (!status) { return std::unexpected(status.error()); }
        return result;
    } else {
        static_assert(traits::always_false_v<V>, "type is not reflectable");
    }
}

} // namespace sculk::reflection::jsonc::detail
