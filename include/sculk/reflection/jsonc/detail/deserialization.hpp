// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#pragma once
#include "sculk/reflection/detail/adapters.hpp"
#include "sculk/reflection/jsonc/detail/concepts.hpp"
#include "sculk/reflection/jsonc/options.hpp"
#include "sculk/reflection/result.hpp"
#include <expected>
#include <functional>
#include <unordered_set>

namespace sculk::reflection::jsonc::detail {

inline std::unexpected<error_info> type_error(std::string message) {
    return std::unexpected(error_info{error_code::type_mismatch, std::move(message)});
}

inline std::unexpected<error_info> invalid_error(std::string message) {
    return std::unexpected(error_info{error_code::invalid_value, std::move(message)});
}

inline std::unexpected<error_info> range_error(std::string message) {
    return std::unexpected(error_info{error_code::value_out_of_range, std::move(message)});
}

inline std::unexpected<error_info> custom_error(std::string message) {
    return std::unexpected(error_info{error_code::conversion_error, std::move(message)});
}

template <typename T>
consteval bool accepts_absent() {
    using V = std::remove_cvref_t<T>;
    if constexpr (concepts::is_renamed<V> || concepts::is_annotated<V> || concepts::is_dispatcher<V>)
        return accepts_absent<decltype(*std::declval<V&>())>();
    else return concepts::is_optional<V> || reflection::detail::adapters::variant_traits<V>::has_monostate;
}

template <typename T, bool O, bool A>
result_t<T> read_number(const basic_jsonc<O, A>& j) {
    if (!j.is_number()) { return type_error(std::format("expected number, got {}", j.type_name())); }
    auto text = j.get_any_number_string();
    if (!text) { return invalid_error(text.error().message()); }
    auto value = string_utils::detail::parse_number<T>(*text);
    if (!value) {
        const auto message = value.error() == error_code::value_out_of_range
                               ? std::format("number '{}' is not representable in the target type", *text)
                               : std::format("invalid number '{}'", *text);
        return std::unexpected(error_info{value.error(), message});
    }
    return *value;
}

template <typename T, bool O>
result_t<> apply_key_comments(T& t, const basic_jsonc<O, true>& j, std::string_view key) {
    if constexpr (concepts::is_renamed<T>) {
        return apply_key_comments(*t, j, key);
    } else if constexpr (concepts::is_annotated<T>) {
        std::vector<std::string> comments;
        auto                     before = j.has_key_before_comments(key);
        if (!before) { return invalid_error(before.error().message()); }
        if (*before) {
            auto c = j.key_before_comments(key);
            if (!c) { return invalid_error(c.error().message()); }
            comments.insert(comments.end(), c->get().begin(), c->get().end());
        }
        auto after = j.has_key_after_comments(key);
        if (!after) { return invalid_error(after.error().message()); }
        if (*after) {
            auto c = j.key_after_comments(key);
            if (!c) { return invalid_error(c.error().message()); }
            comments.insert(comments.end(), c->get().begin(), c->get().end());
        }
        // JSONC access returns an expected and is checked below.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        auto value = j[key];
        if (!value) { return invalid_error(value.error().message()); }
        const auto& before_value = value->get().before_comments();
        const auto& after_value  = value->get().after_comments();
        comments.insert(comments.end(), before_value.begin(), before_value.end());
        comments.insert(comments.end(), after_value.begin(), after_value.end());
        t.set_comments(comments);
        return {};
    } else {
        return {};
    }
}

template <typename T, bool O, bool A, typename F>
result_t<> deserialize_value(T& t, const basic_jsonc<O, A>& j, const deserialization_options& opts, F& formatter) {
    using V = std::remove_cvref_t<T>;
    using J = basic_jsonc<O, A>;
    static_assert(traits::serializer_conversion_count_v<V, O, A> <= 1, "JSONC serializer must define at most one conversion pair");
    if constexpr (std::same_as<V, std::monostate>) {
        if (!j.is_null()) return type_error("expected null");
        t = {};
        return {};
    } else if constexpr (std::same_as<V, bool>) {
        if (!j.is_boolean()) { return type_error(std::format("expected boolean, got {}", j.type_name())); }
        auto value = j.template get<bool>();
        if (!value) { return invalid_error(value.error().message()); }
        t = *value;
        return {};
    } else if constexpr (reflection::concepts::is_arithmetic<V>) {
        auto value = read_number<V>(j);
        if (!value) { return std::unexpected(value.error()); }
        t = *value;
        return {};
    } else if constexpr (concepts::is_jsonc_array<V>) {
        if (!j.is_array()) { return type_error(std::format("expected array, got {}", j.type_name())); }
        V result{};
        for (const auto& value : j) { result.push_back(typename V::jsonc_type(value)); }
        t = std::move(result);
        return {};
    } else if constexpr (concepts::is_jsonc_object<V>) {
        if (!j.is_object()) { return type_error(std::format("expected object, got {}", j.type_name())); }
        auto items = j.items();
        if (!items) { return invalid_error(items.error().message()); }
        V result{};
        // Subscript inserts an object member rather than indexing a sequence.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        for (const auto& [key, value] : *items) { result[key] = typename V::jsonc_type(value); }
        t = std::move(result);
        return {};
    } else if constexpr (concepts::is_jsonc_variant<V>) {
        t = V(j);
        return {};
    } else if constexpr (traits::is_boolean_type_v<V, O, A>) {
        if (!j.is_boolean()) { return type_error(std::format("expected boolean, got {}", j.type_name())); }
        auto value = j.template get<bool>();
        if (!value) { return invalid_error(value.error().message()); }
        auto result = serializer<V>::from_boolean(*value);
        if (!result) { return custom_error("custom boolean deserializer rejected value"); }
        t = std::move(*result);
        return {};
    } else if constexpr (traits::is_signed_type_v<V, O, A> || traits::is_unsigned_type_v<V, O, A> || traits::is_float_type_v<V, O, A>) {
        if constexpr (traits::is_signed_type_v<V, O, A>) {
            using N    = std::remove_cvref_t<traits::serializer_arg_t<decltype(&serializer<V>::from_signed)>>;
            auto value = read_number<N>(j);
            if (!value) { return std::unexpected(value.error()); }
            auto result = serializer<V>::from_signed(*value);
            if (!result) { return custom_error("custom signed deserializer rejected value"); }
            t = std::move(*result);
        } else if constexpr (traits::is_unsigned_type_v<V, O, A>) {
            using N    = std::remove_cvref_t<traits::serializer_arg_t<decltype(&serializer<V>::from_unsigned)>>;
            auto value = read_number<N>(j);
            if (!value) { return std::unexpected(value.error()); }
            auto result = serializer<V>::from_unsigned(*value);
            if (!result) { return custom_error("custom unsigned deserializer rejected value"); }
            t = std::move(*result);
        } else {
            using N    = std::remove_cvref_t<traits::serializer_arg_t<decltype(&serializer<V>::from_float)>>;
            auto value = read_number<N>(j);
            if (!value) { return std::unexpected(value.error()); }
            auto result = serializer<V>::from_float(*value);
            if (!result) { return custom_error("custom float deserializer rejected value"); }
            t = std::move(*result);
        }
        return {};
    } else if constexpr (traits::is_string_type_v<V, O, A>) {
        if (!j.is_string()) { return type_error(std::format("expected string, got {}", j.type_name())); }
        auto value = j.template as<std::string>();
        if (!value) { return invalid_error(value.error().message()); }
        auto result = serializer<V>::from_string(value->get());
        if (!result) { return custom_error("custom string deserializer rejected value"); }
        t = std::move(*result);
        return {};
    } else if constexpr (traits::is_object_type_v<V, O, A>) {
        if (!j.is_object()) { return type_error(std::format("expected object, got {}", j.type_name())); }
        auto value = j.template as<typename J::object_type>();
        if (!value) { return invalid_error(value.error().message()); }
        auto result = serializer<V>::from_object(value->get());
        if (!result) { return custom_error("custom object deserializer rejected value"); }
        t = std::move(*result);
        return {};
    } else if constexpr (traits::is_array_type_v<V, O, A>) {
        if (!j.is_array()) { return type_error(std::format("expected array, got {}", j.type_name())); }
        auto value = j.template as<typename J::array_type>();
        if (!value) { return invalid_error(value.error().message()); }
        auto result = serializer<V>::from_array(value->get());
        if (!result) { return custom_error("custom array deserializer rejected value"); }
        t = std::move(*result);
        return {};
    } else if constexpr (traits::is_high_precision_type_v<V, O, A>) {
        if (!j.is_number()) { return type_error(std::format("expected number, got {}", j.type_name())); }
        auto value = j.get_any_number_string();
        if (!value) { return invalid_error(value.error().message()); }
        auto result = serializer<V>::from_any_number(*value);
        if (!result) { return custom_error("custom number deserializer rejected value"); }
        t = std::move(*result);
        return {};
    } else if constexpr (concepts::is_renamed<V>) {
        return deserialize_value(*t, j, opts, formatter);
    } else if constexpr (concepts::is_annotated<V>) {
        auto result = deserialize_value(*t, j, opts, formatter);
        if (!result) { return result; }
        if constexpr (A) {
            auto        comments = j.get_before_comments();
            const auto& after    = j.after_comments();
            comments.insert(comments.end(), after.begin(), after.end());
            t.set_comments(comments);
        }
        return {};
    } else if constexpr (concepts::is_dispatcher<V>) {
        auto result = deserialize_value(*t, j, opts, formatter);
        if (!result) { return result; }
        t.call();
        return {};
    } else if constexpr (concepts::is_optional<V>) {
        if (j.is_null()) {
            t.reset();
            return {};
        }
        typename V::value_type value{};
        auto                   result = deserialize_value(value, j, opts, formatter);
        if (!result) { return result; }
        t = std::move(value);
        return {};
    } else if constexpr (concepts::is_ranged<V>) {
        auto result = deserialize_value(*t, j, opts, formatter);
        if (!result) { return result; }
        t.fix_range();
        return {};
    } else if constexpr (reflection::concepts::is_enum<V>) {
        if (j.is_string()) {
            auto value = j.template get<std::string>();
            if (!value) { return invalid_error(value.error().message()); }
            auto parsed = string_utils::str_to_enum<V>(*value, opts.enum_cast_case_sensitive);
            if (!parsed) { return invalid_error(std::format("invalid enum value '{}'", *value)); }
            t = *parsed;
        } else {
            auto value = read_number<std::underlying_type_t<V>>(j);
            if (!value) { return std::unexpected(value.error()); }
            t = static_cast<V>(*value);
        }
        return {};
    } else if constexpr (concepts::is_variant<V>) {
        result_t<> status  = std::unexpected(error_info{error_code::type_mismatch, "no variant alternative matched"});
        auto       attempt = [&]<std::size_t Index>(bool strict) {
            using Alternative = std::variant_alternative_t<Index, V>;
            if (status) { return; }
            if (j.is_null() && reflection::detail::adapters::variant_traits<V>::has_monostate && !std::same_as<Alternative, std::monostate>) return;
            if (strict) {
                if constexpr (!std::is_arithmetic_v<Alternative>) {
                    return;
                } else if constexpr (std::same_as<Alternative, bool>) {
                    if (!j.is_boolean()) { return; }
                } else if constexpr (std::is_floating_point_v<Alternative>) {
                    if (!j.is_number_float()) { return; }
                } else {
                    if (!j.is_number_integer()) { return; }
                }
            }
            Alternative value{};
            auto        result = deserialize_value(value, j, opts, formatter);
            if (result) {
                t.template emplace<Index>(std::move(value));
                status = {};
            }
        };
        [&]<std::size_t... Indices>(std::index_sequence<Indices...>) {
            (attempt.template operator()<Indices>(true), ...);
            (attempt.template operator()<Indices>(false), ...);
        }(std::make_index_sequence<std::variant_size_v<V>>{});
        return status;
    } else if constexpr (concepts::is_string_convertible<V>) {
        if (!j.is_string()) { return type_error(std::format("expected string, got {}", j.type_name())); }
        auto value = j.template get<std::string>();
        if (!value) { return invalid_error(value.error().message()); }
        t = std::move(*value);
        return {};
    } else if constexpr (concepts::is_tuple_like<V>) {
        if (!j.is_array() || j.size() != std::tuple_size_v<V>) { return type_error("array size does not match tuple"); }
        V           candidate = t;
        result_t<>  status;
        std::size_t index = 0;
        std::apply(
            [&](auto&... fields) {
                (
                    [&] {
                        if (!status) { return; }
                        // JSONC access returns an expected and is checked below.
                        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
                        auto entry = j[index];
                        if (!entry) {
                            status = invalid_error(entry.error().message());
                            return;
                        }
                        auto result = deserialize_value(fields, entry->get(), opts, formatter);
                        if (!result) { status = std::unexpected(reflection::detail::at_index(std::move(result.error()), index)); }
                        ++index;
                    }(),
                    ...);
            },
            candidate
        );
        if (status) t = std::move(candidate);
        return status;
    } else if constexpr (concepts::is_array_like<V>) {
        if (!j.is_array()) { return type_error(std::format("expected array, got {}", j.type_name())); }
        V           result{};
        std::size_t index = 0;
        for (const auto& entry : j) {
            typename V::value_type value{};
            auto                   status = deserialize_value(value, entry, opts, formatter);
            if (!status) { return std::unexpected(reflection::detail::at_index(std::move(status.error()), index)); }
            if constexpr (traits::has_push_back_method_v<V>) {
                result.push_back(std::move(value));
            } else {
                result.insert(std::move(value));
            }
            ++index;
        }
        t = std::move(result);
        return {};
    } else if constexpr (concepts::is_associative<V>) {
        using Key = typename V::key_type;
        static_assert(traits::serializer_conversion_count_v<Key, O, A> <= 1, "JSONC map key serializer must define at most one conversion pair");
        if (!j.is_object()) { return type_error(std::format("expected object, got {}", j.type_name())); }
        auto items = j.items();
        if (!items) { return invalid_error(items.error().message()); }
        V result{};
        for (const auto& [key, entry] : *items) {
            if (entry.is_null() && !reflection::detail::adapters::variant_traits<typename V::mapped_type>::has_monostate) continue;
            auto converted = string_to_type<Key>(key, opts.enum_cast_case_sensitive);
            if (!converted) {
                error_code code = error_code::invalid_value;
                if constexpr (std::is_arithmetic_v<Key> && !std::same_as<Key, bool>) {
                    auto parsed = string_utils::detail::parse_number<Key>(key);
                    if (!parsed) code = parsed.error();
                }
                return std::unexpected(reflection::detail::at_path(error_info{code, std::format("invalid map key '{}'", key)}, key));
            }
            typename V::mapped_type value{};
            auto                    status = deserialize_value(value, entry, opts, formatter);
            if (!status) { return std::unexpected(reflection::detail::at_path(std::move(status.error()), key)); }
            auto [position, inserted] = result.emplace(std::move(*converted), std::move(value));
            (void)position;
            if (!inserted) {
                return std::unexpected(
                    reflection::detail::at_path(error_info{error_code::duplicate_key, std::format("duplicate converted map key '{}'", key)}, key)
                );
            }
        }
        t = std::move(result);
        return {};
    } else if constexpr (concepts::is_aggregate<V>) {
        if (!j.is_object()) { return type_error(std::format("expected object, got {}", j.type_name())); }
        result_t<>                      status;
        std::unordered_set<std::string> names;
        auto                            input_items = j.items();
        if (!input_items) return invalid_error(input_items.error().message());
        std::unordered_set<std::string> seen_input_names;
        for (const auto& [key, entry] : *input_items) {
            (void)entry;
            if (!seen_input_names.emplace(key).second) {
                reflection::detail::adapters::append_error(
                    status,
                    reflection::detail::at_path(error_info{error_code::duplicate_key, std::format("duplicate field '{}'", key)}, key)
                );
            }
        }
        ::sculk::reflection::detail::aggregate::for_each_field_with_name(t, [&](std::string_view key, auto& field) {
            std::string name(std::invoke(formatter, key));
            if constexpr (traits::is_renamed_v<std::remove_cvref_t<decltype(field)>>) { name = field.view(); }
            if (!names.insert(name).second) {
                reflection::detail::adapters::append_error(
                    status,
                    reflection::detail::at_path(error_info{error_code::duplicate_key, std::format("duplicate field name '{}'", name)}, name)
                );
                return;
            }
            auto contains = j.contains(name);
            if (!contains) {
                reflection::detail::adapters::append_error(
                    status,
                    reflection::detail::at_path(error_info{error_code::invalid_value, contains.error().message()}, name)
                );
                return;
            }
            if (!*contains) {
                if constexpr (accepts_absent<decltype(field)>()) {
                    if (auto result = deserialize_value(field, J(nullptr), opts, formatter); !result)
                        reflection::detail::adapters::append_error(status, reflection::detail::at_path(std::move(result.error()), name));
                } else if (opts.check_missing_fields) {
                    reflection::detail::adapters::append_error(
                        status,
                        reflection::detail::at_path(error_info{error_code::missing_field, std::format("missing field '{}'", name)}, name)
                    );
                }
                return;
            }
            // JSONC access returns an expected and is checked below.
            // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
            auto entry = j[name];
            if (!entry) {
                reflection::detail::adapters::append_error(
                    status,
                    reflection::detail::at_path(error_info{error_code::invalid_value, entry.error().message()}, name)
                );
                return;
            }
            if (entry->get().is_null() && !accepts_absent<decltype(field)>()) {
                if (opts.check_missing_fields) {
                    reflection::detail::adapters::append_error(
                        status,
                        reflection::detail::at_path(error_info{error_code::missing_field, std::format("missing field '{}'", name)}, name)
                    );
                }
                return;
            }
            auto result = deserialize_value(field, entry->get(), opts, formatter);
            if (!result) {
                reflection::detail::adapters::append_error(status, reflection::detail::at_path(std::move(result.error()), name));
                return;
            }
            if constexpr (A) {
                if (auto comments = apply_key_comments(field, j, name); !comments) {
                    reflection::detail::adapters::append_error(
                        status,
                        reflection::detail::at_path(std::move(comments.error()), name)
                    );
                    return;
                }
            }
        });
        if (opts.check_unknown_fields) {
            for (const auto& [key, entry] : *input_items) {
                (void)entry;
                if (!names.contains(key)) {
                    reflection::detail::adapters::append_error(
                        status,
                        reflection::detail::at_path(error_info{error_code::unknown_field, std::format("unknown field '{}'", key)}, key)
                    );
                }
            }
        }
        return status;
    } else {
        static_assert(traits::always_false_v<V>, "type is not reflectable");
    }
}

} // namespace sculk::reflection::jsonc::detail
