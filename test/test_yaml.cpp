// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include "sculk/reflection/yaml/reflection.hpp"
#include "tests.hpp"

#include <algorithm>
#include <deque>
#include <forward_list>
#include <iostream>
#include <limits>
#include <list>
#include <set>
#include <valarray>

namespace y = sculk::reflection::yaml;
namespace r = sculk::reflection;

struct YamlItem {
    r::renamed<int, "item-id"> id{42};
    std::string                name{"example"};
    std::vector<int>           values{1, 2};
    std::optional<bool>        enabled{};
};
struct YamlComments {
    r::annotated<int, "initial comment"> value{1};
};
struct YamlOptionalComments {
    r::annotated<std::optional<int>, "initial comment"> value{1};
};
struct YamlPolicies {
    int                number{42};
    std::optional<int> optional{7};
};
struct YamlErrorAggregation {
    int                                                                              first{11};
    std::vector<int>                                                                 items{3, 4};
    int                                                                              last{33};
    std::variant<std::optional<int>, std::monostate, bool, int, double, std::string> choice{7};
};
struct YamlNestedErrors {
    struct Inner {
        int first{1};
        int second{2};
    } nested;
    std::tuple<int, int> pair{3, 4};
    int                  last{5};
};
struct YamlListener {
    int  calls{};
    void call(int) { ++calls; }
};
struct YamlWrapperErrors {
    r::annotated<int, "original">    annotated{4};
    r::dispatcher<int, YamlListener> dispatched{5};
    y::tagged<int>                   tagged{"!old", 6};
    int                              last{7};
};
struct YamlTaggedValues {
    y::tagged<int>              count;
    y::tagged<std::vector<int>> ports;
};
struct YamlTaggedComment {
    y::tagged<r::annotated<int, "default">> count;
};
struct YamlFormattedChild {
    int                           item_count{3};
    r::renamed<int, "fixed-name"> fixed{4};
    std::map<std::string, int>    values{
        {"untouched", 5}
    };
};
struct YamlFormatted {
    std::vector<YamlFormattedChild> nested{{}};
};
struct YamlPorts {
    std::vector<int> values;
};
struct YamlAliases {
    std::vector<int> first;
    std::vector<int> second;
};
struct YamlAnnotatedAlias {
    std::vector<int>                          first;
    r::annotated<std::vector<int>, "default"> second{};
    int                                       third{};
};
struct YamlInner {
    r::annotated<int, "default field comment"> value{1};
};
struct YamlInnerCollection {
    r::annotated<std::vector<int>, "inner values"> values{
        {1, 2}
    };
};
struct YamlObjectSequence {
    r::annotated<std::vector<YamlInner>, "default sequence comment"> items{{YamlInner{}}};
    std::optional<int>                                               removed{};
    int                                                              added{7};
};
struct YamlContainers {
    std::map<std::string, std::optional<int>> entries;
    std::tuple<int, std::string>              pair;
    std::vector<bool>                         flags;
    r::ranged<int, 0, 10>                     limited{0};
};

struct YamlCustom {
    int number{};
};
template <>
struct sculk::reflection::yaml::serializer<YamlCustom> {
    static std::string               to_string(const YamlCustom& value) { return std::to_string(value.number); }
    static std::optional<YamlCustom> from_string(std::string_view text) {
        if (text == "bad") return std::nullopt;
        auto number = r::string_utils::str_to_num<int>(text);
        if (!number) return std::nullopt;
        return YamlCustom{*number};
    }
};
struct YamlCustomObject {
    int number{};
};
struct YamlNumber {
    std::string text;
};
struct YamlPreference {
    bool flag{};
};
template <>
struct sculk::reflection::yaml::serializer<YamlPreference> {
    static bool                          to_boolean(const YamlPreference& value) { return value.flag; }
    static std::optional<YamlPreference> from_boolean(bool value) { return YamlPreference{value}; }
};
template <>
struct sculk::reflection::yaml::serializer<YamlNumber> {
    static std::string               to_any_number(const YamlNumber& value) { return value.text; }
    static std::optional<YamlNumber> from_any_number(std::string_view text) { return YamlNumber{std::string(text)}; }
};
struct YamlKey {
    int  number{};
    auto operator<=>(const YamlKey&) const = default;
};
struct YamlCoordinate {
    int  x{};
    int  y{};
    auto operator<=>(const YamlCoordinate&) const = default;
};
struct YamlArrayKey {
    int  value{};
    auto operator<=>(const YamlArrayKey&) const = default;
};
using YamlMixedKey = std::variant<int, std::string>;
struct YamlConvertibleKey {
    std::string text{};
    YamlConvertibleKey() = default;
    // NOLINTBEGIN(google-explicit-constructor)
    YamlConvertibleKey(std::string value) : text(std::move(value)) {}
    operator std::string() const { return text; }
    // NOLINTEND(google-explicit-constructor)
    YamlConvertibleKey& operator=(std::string value) {
        text = std::move(value);
        return *this;
    }
    auto operator<=>(const YamlConvertibleKey&) const = default;
};
template <>
struct sculk::reflection::yaml::serializer<YamlConvertibleKey> {
    static std::string                       to_string(const YamlConvertibleKey& key) { return "custom:" + key.text; }
    static std::optional<YamlConvertibleKey> from_string(std::string_view text) {
        if (!text.starts_with("custom:")) return std::nullopt;
        return YamlConvertibleKey{std::string(text.substr(7))};
    }
};
template <>
struct sculk::reflection::yaml::serializer<YamlKey> {
    static std::string            to_string(const YamlKey& value) { return value.number < 0 ? "duplicate" : std::to_string(value.number); }
    static std::optional<YamlKey> from_string(std::string_view text) {
        auto number = r::string_utils::str_to_num<int>(text);
        if (!number) return std::nullopt;
        return YamlKey{*number};
    }
};
template <>
struct sculk::reflection::yaml::serializer<YamlArrayKey> {
    static std::array<int, 1>          to_array(const YamlArrayKey& key) { return {key.value}; }
    static std::optional<YamlArrayKey> from_array(const std::array<int, 1>& value) { return YamlArrayKey{std::get<0>(value)}; }
};
template <>
struct sculk::reflection::yaml::serializer<YamlCustomObject> {
    static std::map<std::string, int> to_object(const YamlCustomObject& value) {
        return {
            {"number", value.number}
        };
    }
    static std::optional<YamlCustomObject> from_object(const std::map<std::string, int>& value) {
        auto found = value.find("number");
        if (found == value.end()) return std::nullopt;
        return YamlCustomObject{found->second};
    }
};
struct YamlNarrowSigned {
    int value{};
};
struct YamlNarrowUnsigned {
    unsigned value{};
};
struct YamlNarrowFloat {
    float value{};
};
template <>
struct sculk::reflection::yaml::serializer<YamlNarrowSigned> {
    static std::int64_t                    to_signed(const YamlNarrowSigned& v) { return v.value; }
    static std::optional<YamlNarrowSigned> from_signed(std::int8_t v) { return YamlNarrowSigned{v}; }
};
template <>
struct sculk::reflection::yaml::serializer<YamlNarrowUnsigned> {
    static std::uint64_t                     to_unsigned(const YamlNarrowUnsigned& v) { return v.value; }
    static std::optional<YamlNarrowUnsigned> from_unsigned(std::uint8_t v) { return YamlNarrowUnsigned{v}; }
};
template <>
struct sculk::reflection::yaml::serializer<YamlNarrowFloat> {
    static long double                    to_float(const YamlNarrowFloat& v) { return v.value; }
    static std::optional<YamlNarrowFloat> from_float(float v) { return YamlNarrowFloat{v}; }
};
struct YamlNarrowValues {
    YamlNarrowSigned   signed_value{7};
    YamlNarrowUnsigned unsigned_value{8};
    YamlNarrowFloat    float_value{9};
    int                last{10};
};
using YamlWrapped = r::renamed<int, "custom-wrapper">;
template <>
struct sculk::reflection::yaml::serializer<YamlWrapped> {
    static std::string                to_string(const YamlWrapped&) { return "special"; }
    static std::optional<YamlWrapped> from_string(std::string_view text) {
        if (text != "special") return std::nullopt;
        return YamlWrapped{73};
    }
};
struct YamlWrappedValue {
    YamlWrapped wrapped{1};
};
using YamlCustomAnnotated = r::annotated<int, "yaml wrapper comment">;
template <>
struct sculk::reflection::yaml::serializer<YamlCustomAnnotated> {
    static std::string                        to_string(const YamlCustomAnnotated&) { return "annotated-special"; }
    static std::optional<YamlCustomAnnotated> from_string(std::string_view text) {
        if (text != "annotated-special") return std::nullopt;
        return YamlCustomAnnotated{73};
    }
};
struct YamlCustomAnnotatedValue {
    YamlCustomAnnotated value{1};
};
using YamlCustomTagged = y::tagged<std::string>;
template <>
struct sculk::reflection::yaml::serializer<YamlCustomTagged> {
    static std::string                     to_string(const YamlCustomTagged&) { return "tagged-special"; }
    static std::optional<YamlCustomTagged> from_string(std::string_view text) {
        if (text != "tagged-special") return std::nullopt;
        return YamlCustomTagged{"", "decoded"};
    }
};
struct YamlCustomTaggedValue {
    YamlCustomTagged value{"!custom", "original"};
};
struct YamlExtended {
    std::list<int>                 sequence{1, 2};
    std::set<int>                  unique{3, 4};
    std::map<int, std::deque<int>> mapping{
        {1, {5, 6}}
    };
    r::annotated<YamlCustom, "custom comment"> custom{YamlCustom{7}};
    YamlCustomObject                           object{8};
    int                                        last{9};
};

int test_yaml() {
    auto forward_list    = y::parse<std::forward_list<int>>("[1, 2, 3]");
    auto forward_output  = forward_list ? y::serialize(*forward_list) : std::expected<std::string, std::string>(std::unexpected("invalid"));
    auto valarray        = y::parse<std::valarray<int>>("[1, 2, 3]");
    auto valarray_output = valarray ? y::serialize(*valarray) : std::expected<std::string, std::string>(std::unexpected("invalid"));
    std::valarray<int>       unchanged{8, 9};
    const std::array<int, 3> expected_valarray{1, 2, 3};
    const std::array<int, 2> expected_unchanged{8, 9};
    std::string              reused_output = "previous value";
    auto                     reused_status = y::serialize(*forward_list, reused_output);
    const std::string        invalid_utf8(1, static_cast<char>(0xff));
    auto                     failed_output = y::serialize(invalid_utf8, reused_output);
    if (!forward_list || *forward_list != std::forward_list<int>{1, 2, 3} || !forward_output || !y::parse<std::forward_list<int>>(*forward_output)
        || !reused_status || reused_output != *forward_output || failed_output || reused_output != *forward_output || !valarray
        || valarray->size() != expected_valarray.size() || !std::equal(std::begin(*valarray), std::end(*valarray), expected_valarray.begin())
        || !valarray_output || !y::parse<std::valarray<int>>(*valarray_output) || y::deserialize(unchanged, "[1, bad]")
        || unchanged.size() != expected_unchanged.size() || !std::equal(std::begin(unchanged), std::end(unchanged), expected_unchanged.begin()))
        return 215;
    std::map<YamlConvertibleKey, int> convertible_keys{
        {YamlConvertibleKey{"name"}, 7}
    };
    auto convertible_output = y::serialize(convertible_keys);
    auto convertible_read   = convertible_output ? y::parse<decltype(convertible_keys)>(*convertible_output)
                                                 : std::expected<decltype(convertible_keys), std::string>(std::unexpected("invalid"));
    if (!convertible_output || convertible_output->find("custom:name") == std::string::npos || !convertible_read
        || *convertible_read != convertible_keys)
        return 216;
    std::map<YamlMixedKey, std::string> mixed_keys{
        {YamlMixedKey{1},                "integer"},
        {YamlMixedKey{std::string{"1"}}, "string" }
    };
    auto mixed_output = y::serialize(mixed_keys);
    auto mixed_read =
        mixed_output ? y::parse<decltype(mixed_keys)>(*mixed_output) : std::expected<decltype(mixed_keys), std::string>(std::unexpected("invalid"));
    std::map<std::pair<int, int>, std::string> tuple_keys{
        {{2, 3}, "spawn"}
    };
    auto tuple_output = y::serialize(tuple_keys);
    auto tuple_read =
        tuple_output ? y::parse<decltype(tuple_keys)>(*tuple_output) : std::expected<decltype(tuple_keys), std::string>(std::unexpected("invalid"));
    std::map<YamlCoordinate, std::string> object_keys{
        {YamlCoordinate{2, 3}, "spawn"}
    };
    auto                                object_output = y::serialize(object_keys);
    auto                                object_read   = object_output ? y::parse<decltype(object_keys)>(*object_output)
                                                                      : std::expected<decltype(object_keys), std::string>(std::unexpected("invalid"));
    std::map<YamlArrayKey, std::string> custom_array_keys{
        {YamlArrayKey{7}, "seven"}
    };
    auto custom_array_output = y::serialize(custom_array_keys);
    auto custom_array_read   = custom_array_output ? y::parse<decltype(custom_array_keys)>(*custom_array_output)
                                                   : std::expected<decltype(custom_array_keys), std::string>(std::unexpected("invalid"));
    std::map<std::optional<int>, std::string> nullable_keys{
        {std::nullopt, "null"},
        {1,            "one" }
    };
    auto nullable_output = y::serialize(nullable_keys);
    auto nullable_read   = nullable_output ? y::parse<decltype(nullable_keys)>(*nullable_output)
                                           : std::expected<decltype(nullable_keys), std::string>(std::unexpected("invalid"));
    auto mixed_input     = y::parse<decltype(mixed_keys)>("{1: integer, \"1\": string}");
    if (!mixed_read || *mixed_read != mixed_keys || !mixed_input || *mixed_input != mixed_keys || !tuple_read || *tuple_read != tuple_keys
        || !object_read || *object_read != object_keys || !custom_array_read || *custom_array_read != custom_array_keys || !nullable_read
        || *nullable_read != nullable_keys || !y::parse<std::map<int, int>>("{!!int 1: 2}") || y::parse<std::map<int, int>>("{!!str 1: 2}")
        || y::parse<std::map<int, int>>("{1: 2, 01: 3}"))
        return 217;
    auto changed_complex_key = y::detail::rewrite("? [1, 2] # coordinate\n: old\n", "? [1, 2]\n: new\n");
    if (!changed_complex_key || changed_complex_key->find("# coordinate") == std::string::npos
        || !y::parse<std::map<std::pair<int, int>, std::string>>(*changed_complex_key))
        return 218;
    for (const auto* duplicate : {
             "{0o13: a, !!int 11: b}",
             "{0x10000000000000000: a, 18446744073709551616: b}",
             "{True: a, !!bool true: b}",
             "{~: a, !!null NULL: b}",
             "{1.50e+9999999999999999999999: a, 15e9999999999999999999998: b}",
             "? [!!int 11, {x: 2, y: 3}]\n: a\n? [0xB, {y: 3, x: 2}]\n: b\n",
         }) {
        auto document = y::document::parse(duplicate);
        if (document || document.error().message().find("duplicate YAML mapping key") == std::string::npos) return 219;
    }
    if (!y::document::parse("{0o13: a, \"11\": b, 11.0: c, 1.0000000000000000001: d, 1.0000000000000000002: e}")) return 220;
    auto canonical_rewrite = y::detail::rewrite("# eleven\n0xB: old\n\"11\": string\n", "11: new\n\"11\": string\n12: added\n");
    if (!canonical_rewrite || canonical_rewrite->find("# eleven\n11: new") == std::string::npos) return 221;

    YamlExtended extended_value{};
    auto         extended_output = y::serialize(extended_value);
    auto extended_read = extended_output ? y::parse<YamlExtended>(*extended_output)
                                         : std::expected<YamlExtended, std::string>(std::unexpected(std::string(extended_output.error().message())));
    if (!extended_read || extended_read->sequence != extended_value.sequence || extended_read->unique != extended_value.unique
        || extended_read->mapping != extended_value.mapping || extended_read->custom.storage().number != 7
        || extended_read->custom.get_comments() != std::vector<std::string>{"custom comment"} || extended_read->object.number != 8)
        return 201;
    auto extended_error = y::deserialize(extended_value, "sequence: [1, bad]\nmapping: {bad: [3]}\ncustom: bad\nlast: 12\n");
    if (extended_error || extended_value.sequence != std::list<int>{1, 2} || extended_value.mapping != std::map<int, std::deque<int>>{{1, {5, 6}}}
        || extended_value.custom.storage().number != 7 || extended_value.custom.get_comments() != std::vector<std::string>{"custom comment"} || extended_value.last != 12)
        return 202;
    if (y::parse<std::map<int, int>>("{1: 1, 01: 2}")) return 203;
    std::map<YamlKey, int> keys{
        {YamlKey{1}, 2}
    };
    auto keys_output = y::serialize(keys);
    auto keys_read   = keys_output ? y::parse<std::map<YamlKey, int>>(*keys_output)
                                   : std::expected<std::map<YamlKey, int>, std::string>(std::unexpected(std::string(keys_output.error().message())));
    if (!keys_read || *keys_read != keys
        || y::serialize(
            std::map<YamlKey, int>{
                {YamlKey{-1}, 1},
                {YamlKey{-2}, 2}
    }
        ))
        return 204;
    std::map<bool, int> bool_keys{
        {false, 1},
        {true,  2}
    };
    auto bool_output = y::serialize(bool_keys);
    auto bool_read   = bool_output ? y::parse<std::map<bool, int>>(*bool_output)
                                   : std::expected<std::map<bool, int>, std::string>(std::unexpected(std::string(bool_output.error().message())));
    if (!bool_read || *bool_read != bool_keys || y::parse<std::map<bool, int>>("{yes: 1}")) return 205;
    auto precise_number = y::serialize(YamlNumber{"123456789012345678901234567890"});
    auto number_read    = precise_number ? y::parse<YamlNumber>(*precise_number)
                                         : std::expected<YamlNumber, std::string>(std::unexpected(std::string(precise_number.error().message())));
    if (!number_read || number_read->text != "123456789012345678901234567890" || y::serialize(YamlNumber{"1x"}) || y::parse<YamlNumber>("\"123\""))
        return 206;
    auto preference_output = y::serialize(YamlPreference{true});
    auto preference_read   = preference_output
                               ? y::parse<YamlPreference>(*preference_output)
                               : std::expected<YamlPreference, std::string>(std::unexpected(std::string(preference_output.error().message())));
    if (!preference_read || !preference_read->flag) return 207;
    YamlNarrowValues narrow{};
    auto             narrow_error = y::deserialize(narrow, "signed_value: 128\nunsigned_value: 256\nfloat_value: 1.0e40\nlast: 11\n");
    if (narrow_error || narrow.signed_value.value != 7 || narrow.unsigned_value.value != 8 || narrow.float_value.value != 9 || narrow.last != 11)
        return 208;
    if (y::deserialize(narrow, "signed_value: -129\n") || narrow.signed_value.value != 7) return 209;
    if (y::deserialize(narrow, "float_value: 1.0e-50\n") || narrow.float_value.value != 9) return 213;
    if (!y::deserialize(narrow, "signed_value: -128\nunsigned_value: 255\nfloat_value: 1.5\n") || narrow.signed_value.value != -128
        || narrow.unsigned_value.value != 255 || narrow.float_value.value != 1.5F)
        return 210;
    auto repeated_set = y::parse<std::set<int>>("[1, 1, 2]");
    if (!repeated_set || *repeated_set != std::set<int>{1, 2}) return 211;
    auto wrapped_output = y::serialize(YamlWrappedValue{});
    auto wrapped_read = wrapped_output ? y::parse<YamlWrappedValue>(*wrapped_output)
                                       : std::expected<YamlWrappedValue, std::string>(std::unexpected(std::string(wrapped_output.error().message())));
    if (!wrapped_output || wrapped_output->find("special") == std::string::npos || !wrapped_read || *wrapped_read->wrapped != 73) return 212;
    auto custom_wrapper_variant = y::parse<std::variant<int, YamlWrapped>>("\"special\"");
    if (!custom_wrapper_variant || custom_wrapper_variant->index() != 1 || *std::get<1>(*custom_wrapper_variant) != 73) return 214;
    auto annotated_output = y::serialize(YamlCustomAnnotatedValue{});
    auto annotated_custom =
        annotated_output ? y::parse<YamlCustomAnnotatedValue>(*annotated_output)
                         : std::expected<YamlCustomAnnotatedValue, std::string>(std::unexpected(std::string(annotated_output.error().message())));
    if (!annotated_custom || *annotated_custom->value != 73
        || annotated_custom->value.get_comments() != std::vector<std::string>{"yaml wrapper comment"})
        return 215;
    auto tagged_custom_output = y::serialize(YamlCustomTaggedValue{});
    auto tagged_custom = tagged_custom_output
                           ? y::parse<YamlCustomTaggedValue>(*tagged_custom_output)
                           : std::expected<YamlCustomTaggedValue, std::string>(std::unexpected(std::string(tagged_custom_output.error().message())));
    if (!tagged_custom || tagged_custom->value.tag != "!custom" || tagged_custom->value.value != "decoded") return 216;
    auto rejected_custom = y::parse<YamlCustom>("bad");
    if (rejected_custom || rejected_custom.error().code() != r::error_code::conversion_error) return 231;

    YamlErrorAggregation errors;
    auto                 error_result = y::deserialize(errors, "first: bad\nitems: [1, bad]\nlast: 99\nchoice: null\n");
    if (error_result || error_result.error().message().find("first") == std::string::npos
        || error_result.error().message().find("items") == std::string::npos || errors.first != 11 || errors.items != std::vector<int>{3, 4}
        || errors.last != 99 || !std::holds_alternative<std::monostate>(errors.choice))
        return 101;
    y::deserialization_options strict_errors;
    strict_errors.check_unknown_fields = true;
    auto strict_error_result           = y::deserialize(errors, "first: !!null bad\nunknown: 1\nitems: [1, bad]\nlast: 101\n", strict_errors);
    if (strict_error_result || strict_error_result.error().message().find("first") == std::string::npos
        || strict_error_result.error().message().find("unknown") == std::string::npos
        || strict_error_result.error().message().find("items") == std::string::npos || errors.last != 101)
        return 116;
    const auto strict_details = strict_error_result.error().details();
    if (strict_details.size() != 3) return 228;
    auto strict_detail = strict_details.begin();
    if (strict_detail->code != r::error_code::invalid_value || strict_detail->path != "/first") return 228;
    ++strict_detail;
    if (strict_detail->code != r::error_code::unknown_field || strict_detail->path != "/unknown") return 228;
    ++strict_detail;
    if (strict_detail->code != r::error_code::invalid_value || strict_detail->path != "/items/1") return 228;
    y::deserialization_options missing_errors;
    missing_errors.check_missing_fields = true;
    auto missing_error_result           = y::deserialize(errors, "first: 1\n", missing_errors);
    if (missing_error_result) return 229;
    bool has_yaml_missing = false;
    for (const auto& detail : missing_error_result.error().details())
        has_yaml_missing = has_yaml_missing || (detail.code == r::error_code::missing_field && detail.path == "/items");
    if (!has_yaml_missing) return 230;
    if (!y::deserialize(errors, "choice: 2.5\n") || !std::holds_alternative<double>(errors.choice)) return 102;
    if (!y::deserialize(errors, "choice: 2\n") || !std::holds_alternative<int>(errors.choice)) return 103;
    if (!y::deserialize(errors, "choice: \"2\"\n") || !std::holds_alternative<std::string>(errors.choice)) return 104;
    if (!y::deserialize(errors, "{}") || !std::holds_alternative<std::monostate>(errors.choice)) return 105;
    auto empty_variant = y::serialize(errors);
    if (!empty_variant || empty_variant->find("choice") != std::string::npos) return 106;
    y::serialization_options variant_keep;
    variant_keep.keep_null = true;
    auto kept_variant      = y::serialize(errors, variant_keep);
    if (!kept_variant || kept_variant->find("choice: null") == std::string::npos) {
        std::cerr << (kept_variant ? *kept_variant : kept_variant.error().message()) << '\n';
        return 107;
    }
    YamlNestedErrors nested_errors;
    auto             nested_result = y::deserialize(nested_errors, "nested: {first: bad, second: 8}\npair: [10, bad]\nlast: 9\n");
    if (nested_result || nested_result.error().message().find("nested") == std::string::npos
        || nested_result.error().message().find("pair") == std::string::npos || nested_errors.nested.first != 1 || nested_errors.nested.second != 8
        || nested_errors.pair != std::tuple{3, 4} || nested_errors.last != 9)
        return 108;
    const auto nested_details = nested_result.error().details();
    if (nested_details.size() != 2) return 221;
    auto nested_detail = nested_details.begin();
    if (nested_detail->code != r::error_code::invalid_value || nested_detail->path != "/nested/first") return 221;
    ++nested_detail;
    if (nested_detail->code != r::error_code::invalid_value || nested_detail->path != "/pair/1") return 221;
    YamlContainers structured_errors;
    auto           structured_result = y::deserialize(structured_errors, "entries: {\"a/b~c\": bad}\npair: [1, []]\n");
    if (structured_result) return 222;
    const auto structured_details = structured_result.error().details();
    if (structured_details.size() != 2) return 222;
    auto structured_detail = structured_details.begin();
    if (structured_detail->path != "/entries/a~1b~0c" || structured_detail->code != r::error_code::invalid_value) return 222;
    ++structured_detail;
    if (structured_detail->path != "/pair/1" || structured_detail->code != r::error_code::type_mismatch) return 222;
    auto numeric_range   = y::parse<int>("2147483648");
    auto numeric_lexical = y::parse<int>("not-a-number");
    if (numeric_range || numeric_range.error().code() != r::error_code::value_out_of_range || numeric_lexical
        || numeric_lexical.error().code() != r::error_code::invalid_value)
        return 223;
    using Mixed           = std::variant<std::string, double, int, bool, std::monostate>;
    auto integer_variant  = y::parse<Mixed>("3");
    auto floating_variant = y::parse<Mixed>("3.5");
    auto boolean_variant  = y::parse<Mixed>("true");
    auto null_variant     = y::parse<Mixed>("null");
    auto string_variant   = y::parse<Mixed>("\"3\"");
    auto tagged_variant   = y::parse<Mixed>("!!str 3");
    auto explicit_float   = y::parse<Mixed>("!!float 3");
    auto integer_to_float = y::parse<std::variant<std::string, double>>("3");
    if (!integer_variant || !std::holds_alternative<int>(*integer_variant) || !floating_variant || !std::holds_alternative<double>(*floating_variant)
        || !boolean_variant || !std::holds_alternative<bool>(*boolean_variant) || !null_variant
        || !std::holds_alternative<std::monostate>(*null_variant) || !string_variant || !std::holds_alternative<std::string>(*string_variant)
        || !tagged_variant || !std::holds_alternative<std::string>(*tagged_variant) || !explicit_float
        || !std::holds_alternative<double>(*explicit_float) || !integer_to_float || !std::holds_alternative<double>(*integer_to_float))
        return 109;
    auto array_variant = y::parse<std::vector<Mixed>>("[null, 1, \"1\"]");
    auto map_variant   = y::parse<std::map<std::string, Mixed>>("{empty: null, number: 3}");
    if (!array_variant || array_variant->size() != 3 || !std::holds_alternative<std::monostate>(array_variant->front()) || !map_variant
        || !map_variant->contains("empty") || !std::holds_alternative<std::monostate>(map_variant->at("empty")))
        return 110;
    auto map_kept = y::serialize(*map_variant, variant_keep);
    if (!map_kept || map_kept->find("empty: null") == std::string::npos) return 111;
    y::deserialization_options missing_strict;
    missing_strict.check_missing_fields = true;
    YamlErrorAggregation strict_value;
    auto                 strict_result = y::deserialize(strict_value, "{first: 1, items: [], last: 2}", missing_strict);
    if (!strict_result || !std::holds_alternative<std::monostate>(strict_value.choice)) return 112;
    if (y::parse<std::variant<int, std::string>>("null")) return 113;
    YamlWrapperErrors wrappers;
    auto              wrapper_result = y::deserialize(wrappers, "# changed\nannotated: bad\ndispatched: bad\ntagged: !new bad\nlast: 8\n");
    if (wrapper_result || *wrappers.annotated != 4 || wrappers.annotated.get_comments() != std::vector<std::string>{"original"}
        || *wrappers.dispatched != 5 || wrappers.dispatched.listener().calls != 0 || wrappers.tagged.value != 6 || wrappers.tagged.tag != "!old"
        || wrappers.last != 8)
        return 114;
    auto repeated      = y::parse<std::variant<int, int>>("4");
    auto repeated_null = y::parse<std::variant<std::monostate, std::monostate>>("null");
    if (!repeated || repeated->index() != 0 || !repeated_null || repeated_null->index() != 0) return 115;
    YamlItem                 item;
    y::serialization_options keep_null;
    keep_null.keep_null = true;
    auto output         = y::serialize(item, keep_null);
    if (!output) {
        std::cerr << output.error().message() << '\n';
        return 1;
    }
    auto parsed = y::parse<YamlItem>(*output);
    if (!parsed) {
        std::cerr << parsed.error().message() << '\n' << *output;
        return 2;
    }
    if (*parsed->id != 42 || parsed->name != "example" || parsed->values != item.values || parsed->enabled) return 3;
    auto yaml = y::parse<YamlItem>("item-id: 7\nname: hello\nvalues: [3, 4]\nenabled: true\n");
    if (!yaml || *yaml->id != 7 || yaml->name != "hello" || yaml->values != std::vector<int>{3, 4} || !yaml->enabled || !*yaml->enabled) return 4;
    auto formatter = [](std::string_view name) { return "x_" + std::string(name); };
    auto formatted = y::serialize(YamlFormatted{}, formatter);
    if (!formatted || formatted->find("x_nested") == std::string::npos || formatted->find("x_item_count") == std::string::npos
        || formatted->find("fixed-name") == std::string::npos || formatted->find("untouched") == std::string::npos
        || formatted->find("x_untouched") != std::string::npos)
        return 76;
    auto formatted_read = y::parse<YamlFormatted>(*formatted, formatter);
    if (!formatted_read || formatted_read->nested.size() != 1 || formatted_read->nested.front().item_count != 3
        || *formatted_read->nested.front().fixed != 4 || formatted_read->nested.front().values.at("untouched") != 5)
        return 77;
    auto collision = [](std::string_view) { return "fixed-name"; };
    if (y::serialize(YamlFormattedChild{}, collision) || y::parse<YamlFormattedChild>("{}", collision)) return 78;
    y::deserialization_options strict;
    strict.check_unknown_fields = true;
    if (y::parse<YamlItem>("item-id: 1\nunknown: 2\n", strict) || y::parse<YamlItem>("item-id: 1\n---\nitem-id: 2\n")
        || y::parse<YamlItem>("item-id: [1]\n"))
        return 5;
    auto missing = y::parse<YamlPolicies>("number: null\nextra: 1\n");
    if (!missing || missing->number != 42 || missing->optional) return 28;
    auto omitted = y::serialize(*missing);
    if (!omitted || omitted->find("optional") != std::string::npos) return 29;
    auto retained = y::serialize(*missing, keep_null);
    if (!retained || retained->find("optional: null") == std::string::npos) return 30;
    constexpr std::string_view original  = "# header\nitem-id: 2 # inline\nname: old\nvalues:\n  # first\n  - 0 # item\n  - 1\n"
                                           "enabled: null\n# tail\n";
    auto                       rewritten = y::detail::rewrite(original, *output);
    if (!rewritten) {
        std::cerr << rewritten.error() << '\n';
        return 6;
    }
    if (rewritten->find("# header") == std::string::npos || rewritten->find("# inline") == std::string::npos
        || rewritten->find("# tail") == std::string::npos || rewritten->find("# first") != std::string::npos
        || rewritten->find("# item") != std::string::npos) {
        std::cerr << *rewritten;
        return 7;
    }
    if (!y::detail::rewrite("item-id: &id 2\nname: old\nvalues: [0, 1]\nenabled: null\n", *output)
        || !y::detail::rewrite("item-id: 2\nname: |\n  text\nvalues: [0, 1]\nenabled: null\n", *output)
        || !y::detail::rewrite("item-id: 2\nname: old\nvalues: [0, 1, 2]\nenabled: null\n", *output))
        return 8;
    auto appended = y::detail::rewrite("# sequence\nvalues: [80, 443] # ports\n", "values: [80, 443, 8080]\n");
    if (!appended || *appended != "# sequence\nvalues: [80, 443, 8080] # ports\n") return 42;
    auto appended_comments = y::detail::rewrite("values: [80, # first\n  443] # ports\n", "values: [80, 443, 8080]\n");
    if (!appended_comments || appended_comments->find("# first") == std::string::npos || appended_comments->find("# ports") == std::string::npos)
        return 43;
    auto changed_append = y::detail::rewrite("values: [80, 443] # ports\n", "values: [81, 443, 8080]\n");
    if (!changed_append || *changed_append != "values: [81, 443, 8080] # ports\n") {
        std::cerr << (changed_append ? *changed_append : changed_append.error()) << '\n';
        return 44;
    }
    auto reordered = y::detail::rewrite("values:\n- 80 # eighty\n- 443 # secure\n", "values: [443, 80]\n");
    if (!reordered || reordered->find("# secure") == std::string::npos || reordered->find("# eighty") == std::string::npos
        || reordered->find("443") > reordered->find("# secure") || reordered->find("# secure") > reordered->find("80")
        || reordered->find("80") > reordered->find("# eighty")) {
        std::cerr << "reordered: " << (reordered ? *reordered : reordered.error()) << '\n';
        return 51;
    }
    auto changed_items = y::detail::rewrite("values:\n- 80 # eighty\n- 443 # secure\n", "values: [81, 443, 8080]\n");
    if (!changed_items || changed_items->find("# eighty") != std::string::npos || changed_items->find("# secure") == std::string::npos) {
        std::cerr << "changed items: " << (changed_items ? *changed_items : changed_items.error()) << '\n';
        return 52;
    }
    auto defaults        = y::serialize(YamlComments{});
    auto without_default = defaults ? y::detail::rewrite("value: 1\nobsolete: 2\n", *defaults)
                                    : std::expected<std::string, std::string>(std::unexpected(std::string(defaults.error().message())));
    if (!without_default || without_default->find("initial comment") != std::string::npos || without_default->find('#') != std::string::npos) {
        std::cerr << "default: " << (without_default ? *without_default : without_default.error()) << '\n';
        return 46;
    }
    constexpr std::string_view old_objects = "# sequence\nitems:\n  - value: 1 # field\nremoved: 2\n";
    auto                       objects     = y::parse<YamlObjectSequence>(old_objects);
    if (!objects || objects->items.storage().empty()) return 47;
    *objects->items.storage().front().value = 3;
    objects->removed.reset();
    objects->items.storage().push_back(YamlInner{});
    auto encoded_objects   = y::serialize(*objects);
    auto rewritten_objects = encoded_objects
                               ? y::detail::rewrite(old_objects, *encoded_objects)
                               : std::expected<std::string, std::string>(std::unexpected(std::string(encoded_objects.error().message())));
    if (!rewritten_objects || rewritten_objects->find("# sequence") == std::string::npos || rewritten_objects->find("# field") == std::string::npos
        || rewritten_objects->find("removed") != std::string::npos || rewritten_objects->find("added") == std::string::npos) {
        std::cerr << "objects: " << (rewritten_objects ? *rewritten_objects : rewritten_objects.error()) << '\n';
        return 48;
    }
    auto with_comments = y::serialize(YamlComments{});
    if (!with_comments) {
        std::cerr << with_comments.error().message();
        return 9;
    }
    if (with_comments->find("initial comment") == std::string::npos) {
        std::cerr << *with_comments;
        return 10;
    }
    y::serialization_options without_comments;
    without_comments.ignore_comments = true;
    auto plain                       = y::serialize(YamlComments{}, without_comments);
    if (!plain || plain->find("initial comment") != std::string::npos) return 37;
    without_comments.indent = 4;
    auto indented           = y::serialize(
        std::map<std::string, std::map<std::string, int>>{
            {"values", {{"one", 1}}}
    },
        without_comments
    );
    if (!indented || indented->find("\n    one:") == std::string::npos) {
        std::cerr << (indented ? *indented : indented.error().message()) << '\n';
        return 41;
    }
    without_comments.indent = 10;
    if (y::serialize(YamlComments{}, without_comments)) return 38;
    auto comments = y::parse<YamlComments>("# documented\nvalue: 3 # inline\n");
    if (!comments || *comments->value != 3 || comments->value.get_comments().empty()) return 11;
    y::deserialization_options ignore_comments;
    ignore_comments.ignore_comments = true;
    auto ignored_comments           = y::parse<YamlComments>("# documented\nvalue: 3 # inline\n", ignore_comments);
    if (!ignored_comments || !ignored_comments->value.get_comments().empty()) return 40;
    auto ignored_null = y::parse<YamlOptionalComments>("# documented\nvalue: null\n", ignore_comments);
    if (!ignored_null || !ignored_null->value.get_comments().empty() || ignored_null->value.storage()) return 45;
    auto uncommented = y::parse<YamlComments>("value: 3\n");
    if (!uncommented || !uncommented->value.get_comments().empty()) return 34;
    auto hex       = y::parse<int>("0x10");
    auto octal     = y::parse<int>("0o10");
    auto plus      = y::parse<int>("+42");
    auto hex_float = y::parse<double>("!!int 0x10");
    auto infinity  = y::parse<double>("-.inf");
    auto nan       = y::parse<double>(".NaN");
    if (!hex || *hex != 16 || !octal || *octal != 8 || !plus || *plus != 42 || !hex_float || *hex_float != 16 || !infinity || !std::isinf(*infinity)
        || *infinity > 0 || !nan || !std::isnan(*nan) || y::parse<int>("0x") || y::parse<unsigned>("-1"))
        return 35;
    auto separated       = y::parse<int>("1_000");
    auto separated_hex   = y::parse<int>("0xCA_FE");
    auto binary          = y::parse<int>("0b1010_0101");
    auto separated_float = y::parse<double>("1_000.2_5");
    auto binary_float    = y::parse<double>("!!int 0b101");
    auto wide_float      = y::parse<long double>("1_000.2_5");
    if (!separated || *separated != 1000 || !separated_hex || *separated_hex != 0xcafe || !binary || *binary != 165 || !separated_float
        || *separated_float != 1000.25 || !binary_float || *binary_float != 5 || !wide_float || *wide_float != 1000.25L
        || y::parse<long double>("1e99999") || y::parse<int>("1__0") || y::parse<int>("0x_10") || y::parse<double>("1_e2"))
        return 80;
    auto bool_stream    = y::serialize_all(std::vector<bool>{true, false});
    auto bool_documents = bool_stream ? y::parse_all<bool>(*bool_stream)
                                      : std::expected<std::vector<bool>, std::string>(std::unexpected(std::string(bool_stream.error().message())));
    if (!bool_documents || *bool_documents != std::vector<bool>{true, false}) return 81;
    std::string bool_stream_buffer = "unchanged";
    if (!y::serialize_all(std::vector<bool>{true, false}, bool_stream_buffer) || bool_stream_buffer != *bool_stream) return 81;
    auto        key_formatter           = [](std::string_view key) { return "formatted_" + std::string(key); };
    auto        formatted_stream        = y::serialize_all(std::vector<YamlItem>{item}, key_formatter);
    std::string formatted_stream_buffer = "unchanged";
    if (!formatted_stream || !y::serialize_all(std::vector<YamlItem>{item}, formatted_stream_buffer, key_formatter)
        || formatted_stream_buffer != *formatted_stream || formatted_stream_buffer.find("formatted_name") == std::string::npos)
        return 224;
    std::string empty_stream_buffer = "non-empty";
    if (!y::serialize_all(std::vector<int>{}, empty_stream_buffer) || !empty_stream_buffer.empty()) return 225;
    y::serialization_options invalid_indent;
    invalid_indent.indent            = 10;
    std::string failed_stream_buffer = "keep this";
    if (y::serialize_all(std::vector<int>{1, 2}, failed_stream_buffer, invalid_indent) || failed_stream_buffer != "keep this") return 226;
    auto emitted_infinity = y::serialize(std::numeric_limits<double>::infinity());
    if (!emitted_infinity || !y::parse<double>(*emitted_infinity) || !std::isinf(*y::parse<double>(*emitted_infinity))) return 36;
    const std::filesystem::path path = "reflection-test-yaml.yaml";
    if (std::filesystem::exists(path)) return 12;
    if (!r::file_utils::write_file(path, original)) return 13;
    auto saved    = y::save_file(item, path, keep_null);
    auto contents = r::file_utils::read_file(path);
    bool ok       = saved && contents && *contents && **contents == *rewritten;
    if (ok) {
        YamlItem loaded;
        ok = y::load_file(loaded, path).has_value() && *loaded.id == 42 && loaded.values == item.values;
    }
    if (ok) {
        YamlItem changed = item;
        changed.values.push_back(3);
        auto updated = y::save_file(changed, path, keep_null);
        auto text    = r::file_utils::read_file(path);
        ok           = updated && text && *text;
        if (ok && text && *text) {
            auto loaded = y::parse<YamlItem>(**text);
            ok          = loaded && loaded->values == changed.values;
        }
    }
    if (ok) {
        ok = r::file_utils::write_file(path, "# ports\nvalues: [80, 443]\n").has_value();
        if (ok)
            ok = y::save_file(
                     YamlPorts{
                         {80, 443, 8080}
            },
                     path
            )
                     .has_value();
        auto extended = r::file_utils::read_file(path);
        ok            = ok && extended && *extended && **extended == "# ports\nvalues: [80, 443, 8080]\n";
    }
    if (ok) {
        y::serialization_options discard;
        discard.ignore_comments     = true;
        ok                          = y::save_file(YamlPorts{{80}}, path, discard).has_value();
        auto saved_without_comments = r::file_utils::read_file(path);
        ok = ok && saved_without_comments && *saved_without_comments && (**saved_without_comments).find('#') == std::string::npos;
    }
    if (ok) {
        ok = r::file_utils::write_file(path, "value: 3\nobsolete: 2\n").has_value();
        YamlComments loaded_comment;
        if (ok) ok = y::load_file(loaded_comment, path).has_value();
        if (ok) ok = y::save_file(loaded_comment, path).has_value();
        auto no_default = r::file_utils::read_file(path);
        ok = ok && no_default && *no_default && (**no_default).find('#') == std::string::npos && (**no_default).find("obsolete") == std::string::npos;
    }
    std::error_code ec;
    std::filesystem::remove(path, ec);
    if (!ok || ec) return 14;
    YamlPorts created_ports{
        {80, 443}
    };
    auto missing_file = y::load_file(created_ports, path);
    if (missing_file || missing_file.error().code() != r::error_code::file_not_found || std::filesystem::exists(path)) return 65;
    if (!y::save_file(created_ports, path)) return 65;
    auto before_load = r::file_utils::read_file(path);
    created_ports.values.clear();
    auto loaded_ports      = y::load_file(created_ports, path);
    auto after_load        = r::file_utils::read_file(path);
    bool load_policy_ok    = loaded_ports && created_ports.values == std::vector<int>{80, 443} && before_load && after_load && *before_load
                          && *after_load && **before_load == **after_load;
    load_policy_ok         = load_policy_ok && r::file_utils::write_file(path, "values: [").has_value();
    auto invalid_read      = y::load_file(created_ports, path, formatter);
    auto preserved_invalid = r::file_utils::read_file(path);
    load_policy_ok         = load_policy_ok && !invalid_read && invalid_read.error().code() == r::error_code::parse_error && preserved_invalid
                          && *preserved_invalid && **preserved_invalid == "values: [";
    auto missing_read      = y::load_file(created_ports, path / "missing", formatter);
    load_policy_ok         = load_policy_ok && !missing_read && missing_read.error().code() == r::error_code::file_not_found;
    auto write_error       = y::save_file(created_ports, path / "child", formatter);
    load_policy_ok         = load_policy_ok && !write_error && write_error.error().code() == r::error_code::file_write_failed;
    y::serialization_options invalid_options;
    invalid_options.indent = 10;
    auto invalid_save      = y::save_file(created_ports, path, formatter, invalid_options);
    load_policy_ok         = load_policy_ok && !invalid_save && invalid_save.error().code() == r::error_code::serialization_error
                          && !invalid_save.error().message().empty();
    y::serialization_options replace_existing;
    replace_existing.keep_extra_comments = false;
    load_policy_ok                       = load_policy_ok && y::save_file(YamlFormatted{}, path, formatter, replace_existing).has_value();
    YamlFormatted file_formatted;
    file_formatted.nested.clear();
    load_policy_ok = load_policy_ok && y::load_file(file_formatted, path, formatter).has_value() && file_formatted.nested.size() == 1
                  && file_formatted.nested.front().item_count == 3;
    load_policy_ok = load_policy_ok && r::file_utils::write_file(path, "# original\nfirst: bad\nitems: [1, bad]\nlast: 99\n").has_value();
    auto                 before_conversion = r::file_utils::read_file(path);
    YamlErrorAggregation rewritten_value;
    auto                 conversion_error = y::load_file(rewritten_value, path);
    auto                 after_conversion = r::file_utils::read_file(path);
    load_policy_ok                        = load_policy_ok && !conversion_error && conversion_error.error().code() == r::error_code::conversion_error
                                         && conversion_error.error().message().find("first") != std::string::npos
                                         && conversion_error.error().message().find("items") != std::string::npos && before_conversion && after_conversion
                                         && *before_conversion && *after_conversion && **before_conversion == **after_conversion;
    std::filesystem::remove(path, ec);
    if (!load_policy_ok || ec) return 66;
    for (const std::string& text : {
             std::string{"a\\nb\"c\nline"},
             std::string{"\xf0\x9f\x98\x80"},
             std::string{"a\0b", 3},
             std::string{}
    }) {
        auto encoded = y::serialize(text);
        auto decoded = encoded ? y::parse<std::string>(*encoded)
                               : std::expected<std::string, std::string>(std::unexpected(std::string(encoded.error().message())));
        if (!decoded || *decoded != text) {
            std::cerr << "YAML string round-trip failed: " << (encoded ? *encoded : encoded.error().message()) << '\n';
            return 15;
        }
    }
    if (y::serialize(std::string{"\xc0\xaf", 2})) return 16;
    auto encoded_comments = y::parse<YamlComments>(*with_comments);
    if (!encoded_comments || encoded_comments->value.get_comments().empty()) return 17;
    YamlComments multi_comment{};
    multi_comment.value.set_comments({"first comment", "second comment"});
    auto encoded_multi = y::serialize(multi_comment);
    if (!encoded_multi) return 25;
    auto parsed_multi = y::parse<YamlComments>(*encoded_multi);
    if (!parsed_multi) return 26;
    std::string joined_comments;
    for (const auto& comment : parsed_multi->value.get_comments()) joined_comments += comment;
    if (joined_comments.find("first comment") == std::string::npos || joined_comments.find("second comment") == std::string::npos) return 27;
    YamlContainers containers{
        {{"first", 3}, {"empty", std::nullopt}},
        {4,            "test"                 },
        {true,         false                  },
        7
    };
    auto encoded_containers = y::serialize(containers);
    auto parsed_containers  = encoded_containers
                                ? y::parse<YamlContainers>(*encoded_containers)
                                : std::expected<YamlContainers, std::string>(std::unexpected(std::string(encoded_containers.error().message())));
    auto expected_entries   = containers.entries;
    expected_entries.erase("empty");
    if (!parsed_containers || parsed_containers->entries != expected_entries || parsed_containers->pair != containers.pair
        || parsed_containers->flags != containers.flags || *parsed_containers->limited != 7)
        return 18;
    auto clamped = y::parse<YamlContainers>("limited: 40\n");
    if (!clamped || *clamped->limited != 10) return 19;
    auto tagged        = y::parse<int>("!!int 4");
    auto tagged_string = y::parse<std::string>("!!str null");
    auto tagged_null   = y::parse<std::optional<int>>("!!null \"null\"");
    if (y::parse<std::string>(std::string{"\"\xc0\xaf\"", 4}) || !tagged || *tagged != 4 || !tagged_string || *tagged_string != "null" || !tagged_null
        || *tagged_null || y::parse<int>("!!str 4") || y::parse<std::optional<int>>("!!null invalid"))
        return 20;
    auto tagged_map = y::parse<YamlPolicies>("!!map {number: !!int 0x10, optional: !!null null}");
    if (!tagged_map || tagged_map->number != 16 || tagged_map->optional) return 53;
    auto custom_tags = y::parse<YamlTaggedValues>("count: !count 42\nports: !<tag:example.org,2026:ports> [80, 443]\n");
    if (!custom_tags || custom_tags->count.tag != "!count" || custom_tags->count.value != 42
        || custom_tags->ports.tag != "!<tag:example.org,2026:ports>" || custom_tags->ports.value != std::vector<int>{80, 443}) {
        std::cerr << "custom tag parse: " << (custom_tags ? "unexpected values" : custom_tags.error().message()) << '\n';
        return 84;
    }
    auto custom_text      = y::serialize(*custom_tags);
    auto custom_roundtrip = custom_text ? y::parse<YamlTaggedValues>(*custom_text)
                                        : std::expected<YamlTaggedValues, std::string>(std::unexpected(std::string(custom_text.error().message())));
    if (!custom_roundtrip || custom_roundtrip->count.tag != custom_tags->count.tag || custom_roundtrip->ports.tag != custom_tags->ports.tag
        || custom_roundtrip->ports.value != custom_tags->ports.value) {
        std::cerr << "custom tag roundtrip: " << (custom_text ? *custom_text : custom_text.error().message()) << '\n';
        return 85;
    }
    constexpr std::string_view tagged_source = "count: !count 42 # count comment\nports: !<tag:example.org,2026:ports> [80, 443] # ports comment\n";
    custom_tags->ports.value.push_back(8080);
    auto modified_tagged  = y::serialize(*custom_tags);
    auto rewritten_tagged = modified_tagged
                              ? y::detail::rewrite(tagged_source, *modified_tagged)
                              : std::expected<std::string, std::string>(std::unexpected(std::string(modified_tagged.error().message())));
    auto reread_tagged    = rewritten_tagged ? y::parse<YamlTaggedValues>(*rewritten_tagged)
                                             : std::expected<YamlTaggedValues, std::string>(std::unexpected(rewritten_tagged.error()));
    if (!reread_tagged || reread_tagged->ports.tag != custom_tags->ports.tag || reread_tagged->ports.value != custom_tags->ports.value
        || rewritten_tagged->find("# count comment") == std::string::npos || rewritten_tagged->find("# ports comment") == std::string::npos) {
        std::cerr << "tagged rewrite: " << (rewritten_tagged ? *rewritten_tagged : rewritten_tagged.error()) << '\n';
        return 86;
    }
    auto tagged_comment = y::parse<YamlTaggedComment>("# from file\ncount: !count 7\n");
    if (!tagged_comment || tagged_comment->count.tag != "!count" || tagged_comment->count.value.get_comments().empty()) return 87;
    auto encoded_tagged_comment = y::serialize(*tagged_comment);
    if (!encoded_tagged_comment || encoded_tagged_comment->find("from file") == std::string::npos) return 88;
    auto bad_tag = y::serialize(y::tagged<int>{"not-a-tag", 1});
    if (bad_tag) return 89;
    auto directive_tag       = y::parse<y::tagged<int>>("%TAG !e! tag:example.org,2026:\n---\n!e!count 7\n");
    auto directive_tag_text  = directive_tag ? y::serialize(*directive_tag)
                                             : std::expected<std::string, std::string>(std::unexpected(std::string(directive_tag.error().message())));
    auto directive_tag_again = directive_tag_text
                                 ? y::parse<y::tagged<int>>(*directive_tag_text)
                                 : std::expected<y::tagged<int>, std::string>(std::unexpected(std::string(directive_tag_text.error().message())));
    if (!directive_tag_again || directive_tag_again->tag != "!<tag:example.org,2026:count>" || directive_tag_again->value != 7) return 109;
    auto stream = y::parse_all<int>("---\n42\n---\n0x10\n");
    if (!stream || *stream != std::vector<int>{42, 16} || y::parse<int>("---\n42\n---\n16\n")) return 74;
    auto stream_text      = y::serialize_all(*stream);
    auto stream_roundtrip = stream_text ? y::parse_all<int>(*stream_text)
                                        : std::expected<std::vector<int>, std::string>(std::unexpected(std::string(stream_text.error().message())));
    if (!stream_roundtrip || *stream_roundtrip != *stream || y::parse_all<int>("---\n42\n---\n[")) return 75;
    auto aliases = y::parse<std::vector<int>>("[&a 1, *a]");
    if (!aliases || *aliases != std::vector<int>{1, 1} || y::parse<std::vector<std::vector<int>>>("&a [*a]")) return 39;
    constexpr std::string_view graph_source = "# graph comment\n&root {loop: *root, type: !custom 7}\n";
    auto                       graph        = y::parse<y::document>(graph_source);
    if (!graph) {
        std::cerr << "graph parse: " << graph.error().message() << '\n';
        return 90;
    }
    auto* graph_root  = fy_document_root(graph->native_handle());
    auto* graph_alias = fy_node_mapping_lookup_by_string(graph_root, "loop", 4);
    if (!graph_alias || !fy_node_is_alias(graph_alias) || fy_node_resolve_alias(graph_alias) != graph_root) return 91;
    y::detail::node_ptr extra_key(fy_node_create_scalar_copy(graph->native_handle(), "extra", 5), fy_node_free);
    y::detail::node_ptr extra_value(fy_node_create_scalar_copy(graph->native_handle(), "1", 1), fy_node_free);
    if (!extra_key || !extra_value || fy_node_mapping_append(graph_root, extra_key.get(), extra_value.get())) return 92;
    (void)extra_key.release();   // NOLINT(bugprone-unused-return-value) -- ownership passed to the mapping
    (void)extra_value.release(); // NOLINT(bugprone-unused-return-value) -- ownership passed to the mapping
    auto graph_text  = y::serialize(*graph);
    auto graph_again = graph_text ? y::parse<y::document>(*graph_text)
                                  : std::expected<y::document, std::string>(std::unexpected(std::string(graph_text.error().message())));
    if (!graph_again || graph_text->find("graph comment") == std::string::npos || graph_text->find("!custom") == std::string::npos) {
        std::cerr << "graph emit: " << (graph_text ? *graph_text : graph_text.error().message()) << '\n';
        return 93;
    }
    auto* again_root  = fy_document_root(graph_again->native_handle());
    auto* again_alias = fy_node_mapping_lookup_by_string(again_root, "loop", 4);
    if (!again_alias || fy_node_resolve_alias(again_alias) != again_root || !fy_node_mapping_lookup_by_string(again_root, "extra", 5)
        || y::parse<y::document>("*missing"))
        return 94;
    constexpr std::string_view graph_alias_comments = "&root\nloop: *root # alias line\nvalue: 7\n# graph tail\n";
    auto                       commented_graph      = y::parse<y::document>(graph_alias_comments);
    auto commented_graph_text = commented_graph
                                  ? y::serialize(*commented_graph)
                                  : std::expected<std::string, std::string>(std::unexpected(std::string(commented_graph.error().message())));
    auto one_comment          = [](std::string_view text, std::string_view comment) {
        auto position = text.find(comment);
        return position != std::string_view::npos && text.find(comment, position + comment.size()) == std::string_view::npos;
    };
    if (!commented_graph_text || !one_comment(*commented_graph_text, "alias line") || !one_comment(*commented_graph_text, "graph tail")) {
        std::cerr << "graph alias comments: " << (commented_graph_text ? *commented_graph_text : commented_graph_text.error().message()) << '\n';
        return 102;
    }
    auto last_alias_graph = y::parse<y::document>("&root\nloop: *root # alias line\n# graph tail\n");
    auto last_alias_text  = last_alias_graph
                              ? y::serialize(*last_alias_graph)
                              : std::expected<std::string, std::string>(std::unexpected(std::string(last_alias_graph.error().message())));
    if (!last_alias_text || !one_comment(*last_alias_text, "alias line") || !one_comment(*last_alias_text, "graph tail")) {
        std::cerr << "last graph alias: " << (last_alias_text ? *last_alias_text : last_alias_text.error().message()) << '\n';
        return 103;
    }
    auto alias_only_graph = y::parse<y::document>("&root\nloop: *root # alias line\n");
    auto alias_only_text  = alias_only_graph
                              ? y::serialize(*alias_only_graph)
                              : std::expected<std::string, std::string>(std::unexpected(std::string(alias_only_graph.error().message())));
    if (!alias_only_text || !one_comment(*alias_only_text, "alias line")) {
        std::cerr << "sole graph alias: " << (alias_only_text ? *alias_only_text : alias_only_text.error().message()) << '\n';
        return 104;
    }
    auto commented_stream      = y::parse_all<y::document>("---\n&root\nloop: *root # alias line\n# graph tail\n...\n---\n42\n");
    auto commented_stream_text = commented_stream
                                   ? y::serialize_all(*commented_stream)
                                   : std::expected<std::string, std::string>(std::unexpected(std::string(commented_stream.error().message())));
    if (!commented_stream_text || !one_comment(*commented_stream_text, "alias line") || !one_comment(*commented_stream_text, "graph tail"))
        return 105;
    auto alias_sequence      = y::parse<y::document>("&root\n- *root # item alias\n# sequence tail\n");
    auto alias_sequence_text = alias_sequence
                                 ? y::serialize(*alias_sequence)
                                 : std::expected<std::string, std::string>(std::unexpected(std::string(alias_sequence.error().message())));
    if (!alias_sequence_text || !one_comment(*alias_sequence_text, "item alias") || !one_comment(*alias_sequence_text, "sequence tail")) {
        std::cerr << "sequence alias comments: " << (alias_sequence_text ? *alias_sequence_text : alias_sequence_text.error().message()) << '\n';
        return 108;
    }
    auto graph_stream   = y::parse_all<y::document>("---\n&root [*root]\n---\n!custom 7\n");
    auto emitted_stream = graph_stream ? y::serialize_all(*graph_stream)
                                       : std::expected<std::string, std::string>(std::unexpected(std::string(graph_stream.error().message())));
    auto reread_stream  = emitted_stream
                            ? y::parse_all<y::document>(*emitted_stream)
                            : std::expected<std::vector<y::document>, std::string>(std::unexpected(std::string(emitted_stream.error().message())));
    if (!reread_stream || reread_stream->size() != 2) {
        std::cerr << "graph stream: " << (emitted_stream ? *emitted_stream : emitted_stream.error().message()) << '\n'
                  << (reread_stream ? "unexpected document count" : reread_stream.error().message()) << '\n';
        return 95;
    }
    auto directive_stream = y::parse_all<y::document>("---\n&root [*root]\n...\n%TAG !e! tag:example.org,2026:\n---\n!e!thing {value: 7}\n");
    auto directive_text   = directive_stream
                              ? y::serialize_all(*directive_stream)
                              : std::expected<std::string, std::string>(std::unexpected(std::string(directive_stream.error().message())));
    auto directive_again  = directive_text
                              ? y::parse_all<y::document>(*directive_text)
                              : std::expected<std::vector<y::document>, std::string>(std::unexpected(std::string(directive_text.error().message())));
    if (!directive_again || directive_again->size() != 2) {
        std::cerr << "directive stream: " << (directive_text ? *directive_text : directive_text.error().message()) << '\n'
                  << (directive_again ? "unexpected document count" : directive_again.error().message()) << '\n';
        return 99;
    }
    std::vector<y::document> separate_documents;
    auto                     first_document  = y::parse<y::document>("&root [*root]");
    auto                     second_document = y::parse<y::document>("%TAG !e! tag:example.org,2026:\n---\n!e!thing {value: 7}\n");
    if (!first_document || !second_document) return 100;
    separate_documents.push_back(std::move(*first_document));
    separate_documents.push_back(std::move(*second_document));
    auto        separate_text          = y::serialize_all(separate_documents);
    std::string document_stream_buffer = "unchanged";
    if (!separate_text || !y::serialize_all(separate_documents, document_stream_buffer) || document_stream_buffer != *separate_text) return 227;
    auto separate_again = separate_text
                            ? y::parse_all<y::document>(*separate_text)
                            : std::expected<std::vector<y::document>, std::string>(std::unexpected(std::string(separate_text.error().message())));
    if (!separate_again || separate_again->size() != 2) {
        std::cerr << "separate document stream: " << (separate_text ? *separate_text : separate_text.error().message()) << '\n';
        return 101;
    }
    if (!r::file_utils::write_file(path, graph_source)) return 96;
    y::document file_graph;
    if (!y::load_file(file_graph, path) || !y::save_file(file_graph, path)) return 97;
    auto file_graph_text  = r::file_utils::read_file(path);
    auto file_graph_again = file_graph_text && *file_graph_text ? y::parse<y::document>(**file_graph_text)
                                                                : std::expected<y::document, std::string>(std::unexpected("cannot read file"));
    std::filesystem::remove(path, ec);
    if (ec || !file_graph_again || !file_graph_text || !*file_graph_text || (**file_graph_text).find("graph comment") == std::string::npos) return 98;
    if (!r::file_utils::write_file(path, tagged_source)) return 106;
    auto saved_tagged       = y::save_file(*custom_tags, path);
    auto saved_tagged_text  = r::file_utils::read_file(path);
    auto saved_tagged_value = saved_tagged_text && *saved_tagged_text
                                ? y::parse<YamlTaggedValues>(**saved_tagged_text)
                                : std::expected<YamlTaggedValues, std::string>(std::unexpected("cannot read file"));
    std::filesystem::remove(path, ec);
    if (ec || !saved_tagged || !saved_tagged_value || saved_tagged_value->ports.tag != custom_tags->ports.tag
        || saved_tagged_value->ports.value != custom_tags->ports.value || !saved_tagged_text || !*saved_tagged_text
        || (**saved_tagged_text).find("ports comment") == std::string::npos)
        return 107;
    constexpr std::string_view alias_document = "# shared\nfirst: &ports [80, 443]\nsecond: *ports # second\n";
    auto                       alias_values   = y::parse<YamlAliases>(alias_document);
    if (!alias_values || alias_values->first != alias_values->second) return 67;
    alias_values->second.push_back(8080);
    auto alias_serialized = y::serialize(*alias_values);
    auto alias_rewritten  = alias_serialized
                              ? y::detail::rewrite(alias_document, *alias_serialized)
                              : std::expected<std::string, std::string>(std::unexpected(std::string(alias_serialized.error().message())));
    if (!alias_rewritten || alias_rewritten->find("# shared") == std::string::npos || alias_rewritten->find("# second") == std::string::npos) {
        std::cerr << "alias rewrite: " << (alias_rewritten ? *alias_rewritten : alias_rewritten.error()) << '\n';
        return 68;
    }
    auto aliases_again = y::parse<YamlAliases>(*alias_rewritten);
    if (!aliases_again || aliases_again->first != std::vector<int>{80, 443} || aliases_again->second != std::vector<int>{80, 443, 8080}) return 69;
    constexpr std::string_view alias_tail           = "first: &ports [80, 443]\nsecond: *ports # alias comment\n# file tail\n";
    auto                       alias_tail_rewritten = y::detail::rewrite(alias_tail, "first: [80, 443]\nsecond: [80, 443, 8080]\n");
    auto                       occurs_once          = [](std::string_view text, std::string_view needle) {
        const auto first = text.find(needle);
        return first != std::string_view::npos && text.find(needle, first + needle.size()) == std::string_view::npos;
    };
    if (!alias_tail_rewritten || !occurs_once(*alias_tail_rewritten, "# alias comment") || !occurs_once(*alias_tail_rewritten, "# file tail")) {
        std::cerr << "alias tail: " << (alias_tail_rewritten ? *alias_tail_rewritten : alias_tail_rewritten.error()) << '\n';
        return 82;
    }
    constexpr std::string_view nested_alias = "group:\n  first: &ports [80, 443]\n  second: *ports # nested alias\n  # nested tail\nnext: 1\n";
    auto nested_rewritten                   = y::detail::rewrite(nested_alias, "group:\n  first: [80, 443]\n  second: [80, 443, 8080]\nnext: 2\n");
    if (!nested_rewritten || !occurs_once(*nested_rewritten, "# nested alias") || !occurs_once(*nested_rewritten, "# nested tail")) {
        std::cerr << "nested alias: " << (nested_rewritten ? *nested_rewritten : nested_rewritten.error()) << '\n';
        return 83;
    }
    auto alias_annotated = y::parse<YamlAnnotatedAlias>(alias_document);
    if (!alias_annotated) return 70;
    std::string alias_comments;
    for (const auto& comment : alias_annotated->second.get_comments()) alias_comments += comment;
    if (alias_comments.find("second") == std::string::npos) return 71;
    constexpr std::string_view middle_alias = "first: &ports [80, 443]\nsecond: *ports # second\nthird: 1\n";
    auto                       middle       = y::parse<YamlAnnotatedAlias>(middle_alias);
    if (!middle || middle->second.get_comments().empty() || middle->third != 1) return 72;
    *middle->second       = {80, 443, 8080};
    auto middle_text      = y::serialize(*middle);
    auto middle_rewritten = middle_text ? y::detail::rewrite(middle_alias, *middle_text)
                                        : std::expected<std::string, std::string>(std::unexpected(std::string(middle_text.error().message())));
    if (!middle_rewritten || middle_rewritten->find("# second") == std::string::npos) {
        std::cerr << "middle alias: " << (middle_rewritten ? *middle_rewritten : middle_rewritten.error()) << '\n';
        return 73;
    }
    auto root_comment = y::serialize(r::annotated<int, "root comment">{2});
    if (!root_comment || root_comment->find("root comment") == std::string::npos) return 21;
    auto root_read = y::parse<r::annotated<int>>(*root_comment);
    if (!root_read || *(*root_read) != 2 || root_read->get_comments().empty()) return 22;
    auto seq_comment = y::serialize(std::vector<r::annotated<int, "item comment">>{2});
    if (!seq_comment || seq_comment->find("item comment") == std::string::npos) return 23;
    auto container_comment = y::serialize(
        r::annotated<std::vector<int>, "sequence comment">{
            {1, 2}
    }
    );
    if (!container_comment) {
        std::cerr << "root collection comment: " << container_comment.error().message() << '\n';
        return 24;
    }
    if (container_comment->find("sequence comment") == std::string::npos) return 24;
    auto root_collection = y::parse<r::annotated<std::vector<int>>>(*container_comment);
    if (!root_collection || root_collection->get_comments().empty() || root_collection->storage() != std::vector<int>{1, 2}) return 32;
    auto nested_comment = y::serialize(std::vector<r::annotated<std::vector<int>, "inner sequence">>{{{1, 2}}});
    if (!nested_comment || nested_comment->find("inner sequence") == std::string::npos) return 31;
    auto nested_collection = y::parse<std::vector<r::annotated<std::vector<int>>>>(*nested_comment);
    if (!nested_collection || nested_collection->size() != 1 || nested_collection->front().get_comments().empty()) return 33;
    auto objects_with_collection = y::serialize(std::vector<YamlInnerCollection>{{}});
    if (!objects_with_collection) {
        std::cerr << "objects with collection: " << objects_with_collection.error().message() << '\n';
        return 49;
    }
    auto read_objects_with_collection = y::parse<std::vector<YamlInnerCollection>>(*objects_with_collection);
    if (!read_objects_with_collection || read_objects_with_collection->empty() || read_objects_with_collection->front().values.get_comments().empty())
        return 50;
    std::vector<YamlInner> multi_field(1);
    multi_field.front().value.set_comments({"first", "second"});
    auto encoded_field_comments = y::serialize(multi_field);
    if (!encoded_field_comments) {
        std::cerr << "multiple sequence field comments: " << encoded_field_comments.error().message() << '\n';
        return 54;
    }
    auto decoded_field_comments = y::parse<std::vector<YamlInner>>(*encoded_field_comments);
    if (!decoded_field_comments || decoded_field_comments->empty()) return 55;
    std::string field_comments;
    for (const auto& comment : decoded_field_comments->front().value.get_comments()) field_comments += comment;
    if (field_comments.find("first") == std::string::npos || field_comments.find("second") == std::string::npos) return 56;
    auto annotated_objects = y::serialize(std::vector<r::annotated<YamlInner, "item comment">>{{YamlInner{}}});
    if (!annotated_objects) {
        std::cerr << "annotated objects: " << annotated_objects.error().message() << '\n';
        return 57;
    }
    auto parsed_annotated_objects = y::parse<std::vector<r::annotated<YamlInner>>>(*annotated_objects);
    if (!parsed_annotated_objects || parsed_annotated_objects->empty() || parsed_annotated_objects->front().get_comments().empty()
        || parsed_annotated_objects->front().storage().value.get_comments().empty())
        return 58;
    std::string item_comments, inner_comments;
    for (const auto& comment : parsed_annotated_objects->front().get_comments()) item_comments += comment;
    for (const auto& comment : parsed_annotated_objects->front().storage().value.get_comments()) inner_comments += comment;
    if (item_comments.find("item comment") == std::string::npos || item_comments.find("default field comment") != std::string::npos
        || inner_comments.find("default field comment") == std::string::npos || inner_comments.find("item comment") != std::string::npos)
        return 59;
    std::vector<r::annotated<YamlInner, "item comment">> multi_annotated{{YamlInner{}}};
    multi_annotated.front().storage().value.set_comments({"first field", "second field"});
    auto encoded_multi_annotated = y::serialize(multi_annotated);
    if (!encoded_multi_annotated) {
        std::cerr << "multiline annotated object: " << encoded_multi_annotated.error().message() << '\n';
        return 62;
    }
    auto parsed_multi_annotated = y::parse<std::vector<r::annotated<YamlInner>>>(*encoded_multi_annotated);
    if (!parsed_multi_annotated || parsed_multi_annotated->empty()) return 63;
    std::string split_comments;
    for (const auto& comment : parsed_multi_annotated->front().storage().value.get_comments()) split_comments += comment;
    if (split_comments.find("first field") == std::string::npos || split_comments.find("second field") == std::string::npos) return 64;
    auto annotated_collection_objects = y::serialize(std::vector<r::annotated<YamlInnerCollection, "item comment">>{{YamlInnerCollection{}}});
    if (!annotated_collection_objects) {
        std::cerr << "annotated collection objects: " << annotated_collection_objects.error().message() << '\n';
        return 60;
    }
    auto parsed_collection_objects = y::parse<std::vector<r::annotated<YamlInnerCollection>>>(*annotated_collection_objects);
    if (!parsed_collection_objects || parsed_collection_objects->empty() || parsed_collection_objects->front().get_comments().empty()
        || parsed_collection_objects->front().storage().values.get_comments().empty())
        return 61;
    return 0;
}
