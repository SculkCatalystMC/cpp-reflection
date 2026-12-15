// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include "sculk/reflection/toml/reflection.hpp"
#include "tests.hpp"

#include <deque>
#include <iostream>
#include <list>
#include <set>

namespace t = sculk::reflection::toml;
namespace r = sculk::reflection;

enum class TomlMode { fast, safe };
enum class TomlBoolEnum : bool { off, on };
struct TomlInner {
    int first{1};
    int second{2};
};
struct TomlConfig {
    r::annotated<int, "default comment">                         count{5};
    r::renamed<std::string, "display-name">                      name{"example"};
    std::optional<int>                                           optional{7};
    std::variant<std::monostate, bool, int, double, std::string> choice{7};
    std::vector<int>                                             numbers{3, 4};
    TomlMode                                                     mode{TomlMode::fast};
    TomlInner                                                    nested{};
    int                                                          last{4};
};
struct TomlDates {
    ::toml::local_date      date{};
    ::toml::local_time      time{};
    ::toml::local_datetime  local{};
    ::toml::offset_datetime offset{};
};
struct TomlArrays {
    std::vector<std::optional<int>> values;
};
struct TomlPrecision {
    double             number{};
    ::toml::local_time time{};
};
struct TomlFloat {
    double number{};
};
struct TomlContainers {
    std::map<std::string, int>   values;
    std::tuple<int, std::string> pair;
    std::array<int, 2>           fixed{};
    std::vector<bool>            flags;
    std::variant<int, int>       repeated;
    r::ranged<int, 0, 10>        limited{0};
};
struct TomlObjectList {
    std::vector<TomlInner> items;
};
struct TomlAnnotatedInner {
    r::annotated<int, "field comment"> first{1};
};
struct TomlAnnotatedList {
    r::annotated<std::vector<TomlAnnotatedInner>, "list comment"> items{{TomlAnnotatedInner{}}};
};
struct TomlUnsigned {
    std::uint64_t number{};
};
struct TomlVariantWrappers {
    std::variant<double, r::annotated<int, "integer">> number;
};
struct TomlIntegers {
    char         character{};
    wchar_t      wide{};
    char16_t     utf16{};
    char32_t     utf32{};
    TomlBoolEnum flag{TomlBoolEnum::on};
};

struct TomlCustom {
    int number{};
};
template <>
struct sculk::reflection::toml::serializer<TomlCustom> {
    static std::string               to_string(const TomlCustom& value) { return std::to_string(value.number); }
    static std::optional<TomlCustom> from_string(std::string_view text) {
        auto number = r::string_utils::str_to_num<int>(text);
        if (!number) return std::nullopt;
        return TomlCustom{*number};
    }
};
struct TomlCustomArray {
    int number{};
};
struct TomlNumber {
    std::string text;
};
struct TomlPreference {
    bool flag{};
};
template <>
struct sculk::reflection::toml::serializer<TomlPreference> {
    static bool                          to_boolean(const TomlPreference& value) { return value.flag; }
    static std::optional<TomlPreference> from_boolean(bool value) { return TomlPreference{value}; }
    static std::string                   to_string(const TomlPreference&) { return "other"; }
    static std::optional<TomlPreference> from_string(std::string_view) { return TomlPreference{false}; }
};
template <>
struct sculk::reflection::toml::serializer<TomlNumber> {
    static std::string               to_any_number(const TomlNumber& value) { return value.text; }
    static std::optional<TomlNumber> from_any_number(std::string_view text) { return TomlNumber{std::string(text)}; }
};
struct TomlKey {
    int  number{};
    auto operator<=>(const TomlKey&) const = default;
};
template <>
struct sculk::reflection::toml::serializer<TomlKey> {
    static std::string            to_string(const TomlKey& value) { return value.number < 0 ? "duplicate" : std::to_string(value.number); }
    static std::optional<TomlKey> from_string(std::string_view text) {
        auto number = r::string_utils::str_to_num<int>(text);
        if (!number) return std::nullopt;
        return TomlKey{*number};
    }
};
template <>
struct sculk::reflection::toml::serializer<TomlCustomArray> {
    static std::vector<int>               to_array(const TomlCustomArray& value) { return {value.number}; }
    static std::optional<TomlCustomArray> from_array(const std::vector<int>& value) {
        if (value.size() != 1) return std::nullopt;
        return TomlCustomArray{value.front()};
    }
};
struct TomlNarrowSigned {
    int value{};
};
struct TomlNarrowUnsigned {
    unsigned value{};
};
struct TomlNarrowFloat {
    float value{};
};
template <>
struct sculk::reflection::toml::serializer<TomlNarrowSigned> {
    static std::int64_t                    to_signed(const TomlNarrowSigned& v) { return v.value; }
    static std::optional<TomlNarrowSigned> from_signed(std::int8_t v) { return TomlNarrowSigned{v}; }
};
template <>
struct sculk::reflection::toml::serializer<TomlNarrowUnsigned> {
    static std::uint64_t                     to_unsigned(const TomlNarrowUnsigned& v) { return v.value; }
    static std::optional<TomlNarrowUnsigned> from_unsigned(std::uint8_t v) { return TomlNarrowUnsigned{v}; }
};
template <>
struct sculk::reflection::toml::serializer<TomlNarrowFloat> {
    static long double                    to_float(const TomlNarrowFloat& v) { return v.value; }
    static std::optional<TomlNarrowFloat> from_float(float v) { return TomlNarrowFloat{v}; }
};
struct TomlNarrowValues {
    TomlNarrowSigned   signed_value{7};
    TomlNarrowUnsigned unsigned_value{8};
    TomlNarrowFloat    float_value{9};
    int                last{10};
};
using TomlWrapped = r::renamed<int, "custom-wrapper">;
template <>
struct sculk::reflection::toml::serializer<TomlWrapped> {
    static std::string                to_string(const TomlWrapped&) { return "special"; }
    static std::optional<TomlWrapped> from_string(std::string_view text) {
        if (text != "special") return std::nullopt;
        return TomlWrapped{73};
    }
};
struct TomlWrappedValue {
    TomlWrapped wrapped{1};
};
using TomlCustomAnnotated = r::annotated<int, "toml wrapper comment">;
template <>
struct sculk::reflection::toml::serializer<TomlCustomAnnotated> {
    static std::string                        to_string(const TomlCustomAnnotated&) { return "annotated-special"; }
    static std::optional<TomlCustomAnnotated> from_string(std::string_view text) {
        if (text != "annotated-special") return std::nullopt;
        return TomlCustomAnnotated{73};
    }
};
struct TomlCustomAnnotatedValue {
    TomlCustomAnnotated value{1};
};
struct TomlExtended {
    std::list<int>                 sequence{1, 2};
    std::set<int>                  unique{3, 4};
    std::map<int, std::deque<int>> mapping{
        {1, {5, 6}}
    };
    r::annotated<TomlCustom, "custom comment"> custom{TomlCustom{7}};
    TomlCustomArray                            array{8};
    int                                        last{9};
};

int test_toml() {
    TomlExtended extended{};
    auto         extended_output = t::serialize(extended);
    auto         extended_read   = extended_output ? t::parse<TomlExtended>(*extended_output)
                                                   : std::expected<TomlExtended, std::string>(std::unexpected(extended_output.error()));
    if (!extended_read || extended_read->sequence != extended.sequence || extended_read->unique != extended.unique
        || extended_read->mapping != extended.mapping || extended_read->custom.storage().number != 7
        || extended_read->custom.get_comments() != std::vector<std::string>{"custom comment"} || extended_read->array.number != 8)
        return 201;
    auto extended_error = t::deserialize(extended, "sequence = [1, \"bad\"]\ncustom = \"bad\"\nlast = 12\n[mapping]\nbad = [3]\n");
    if (extended_error || extended.sequence != std::list<int>{1, 2} || extended.mapping != std::map<int, std::deque<int>>{{1, {5, 6}}}
        || extended.custom.storage().number != 7 || extended.custom.get_comments() != std::vector<std::string>{"custom comment"} || extended.last != 12)
        return 202;
    if (t::parse<std::map<int, int>>("\"1\" = 1\n\"01\" = 2\n")) return 203;
    std::map<TomlKey, int> keys{
        {TomlKey{1}, 2}
    };
    auto keys_output = t::serialize(keys);
    auto keys_read   = keys_output ? t::parse<std::map<TomlKey, int>>(*keys_output)
                                   : std::expected<std::map<TomlKey, int>, std::string>(std::unexpected(keys_output.error()));
    if (!keys_read || *keys_read != keys
        || t::serialize(
            std::map<TomlKey, int>{
                {TomlKey{-1}, 1},
                {TomlKey{-2}, 2}
    }
        ))
        return 204;
    std::map<bool, int> bool_keys{
        {false, 1},
        {true,  2}
    };
    auto bool_output = t::serialize(bool_keys);
    auto bool_read   = bool_output ? t::parse<std::map<bool, int>>(*bool_output)
                                   : std::expected<std::map<bool, int>, std::string>(std::unexpected(bool_output.error()));
    if (!bool_read || *bool_read != bool_keys || t::parse<std::map<bool, int>>("yes = 1\n")) return 205;
    auto number_output = t::serialize(
        std::map<std::string, TomlNumber>{
            {"n", {"123"}}
    }
    );
    auto number_read = number_output ? t::parse<std::map<std::string, TomlNumber>>(*number_output)
                                     : std::expected<std::map<std::string, TomlNumber>, std::string>(std::unexpected(number_output.error()));
    if (!number_read || number_read->at("n").text != "123"
        || t::serialize(
            std::map<std::string, TomlNumber>{
                {"n", {"9223372036854775808"}}
    }
        )
        || t::serialize(std::map<std::string, TomlNumber>{{"n", {"1x"}}}))
        return 206;
    auto preference_output = t::serialize(
        std::map<std::string, TomlPreference>{
            {"p", {true}}
    }
    );
    auto preference_read = preference_output
                             ? t::parse<std::map<std::string, TomlPreference>>(*preference_output)
                             : std::expected<std::map<std::string, TomlPreference>, std::string>(std::unexpected(preference_output.error()));
    if (!preference_read || !preference_read->at("p").flag) return 207;
    TomlNarrowValues narrow{};
    auto             narrow_error = t::deserialize(narrow, "signed_value = 128\nunsigned_value = 256\nfloat_value = 1.0e40\nlast = 11\n");
    if (narrow_error || narrow.signed_value.value != 7 || narrow.unsigned_value.value != 8 || narrow.float_value.value != 9 || narrow.last != 11)
        return 208;
    if (t::deserialize(narrow, "signed_value = -129\n") || narrow.signed_value.value != 7) return 209;
    if (t::deserialize(narrow, "float_value = 1.0e-50\n") || narrow.float_value.value != 9) return 213;
    if (!t::deserialize(narrow, "signed_value = -128\nunsigned_value = 255\nfloat_value = 1.5\n") || narrow.signed_value.value != -128
        || narrow.unsigned_value.value != 255 || narrow.float_value.value != 1.5F)
        return 210;
    auto repeated_set = t::parse<std::map<std::string, std::set<int>>>("numbers = [1, 1, 2]\n");
    if (!repeated_set || repeated_set->at("numbers") != std::set<int>{1, 2}) return 211;
    auto wrapped_output = t::serialize(TomlWrappedValue{});
    auto wrapped_read   = wrapped_output ? t::parse<TomlWrappedValue>(*wrapped_output)
                                         : std::expected<TomlWrappedValue, std::string>(std::unexpected(wrapped_output.error()));
    if (!wrapped_output || wrapped_output->find("special") == std::string::npos || !wrapped_read || *wrapped_read->wrapped != 73) return 212;
    auto custom_wrapper_variant = t::parse<std::map<std::string, std::variant<int, TomlWrapped>>>("value = \"special\"\n");
    if (!custom_wrapper_variant || custom_wrapper_variant->at("value").index() != 1 || *std::get<1>(custom_wrapper_variant->at("value")) != 73)
        return 214;
    auto annotated_output = t::serialize(TomlCustomAnnotatedValue{});
    auto annotated_custom = annotated_output ? t::parse<TomlCustomAnnotatedValue>(*annotated_output)
                                             : std::expected<TomlCustomAnnotatedValue, std::string>(std::unexpected(annotated_output.error()));
    if (!annotated_custom || *annotated_custom->value != 73
        || annotated_custom->value.get_comments() != std::vector<std::string>{"toml wrapper comment"})
        return 215;

    TomlConfig                 value;
    constexpr std::string_view input  = "# current\ncount = 12\n\"display-name\" = \"hello\"\nchoice = 2.5\n"
                                        "numbers = [1, 2]\nmode = \"safe\"\nlast = 11\n[nested]\nfirst = 6\nsecond = 8\n";
    auto                       parsed = t::deserialize(value, input);
    if (!parsed || *value.count != 12 || value.count.get_comments() != std::vector<std::string>{"current"} || *value.name != "hello" || value.optional
        || !std::holds_alternative<double>(value.choice) || value.numbers != std::vector<int>{1, 2} || value.mode != TomlMode::safe
        || value.nested.first != 6 || value.last != 11)
        return 1;
    auto output = t::serialize(value);
    if (!output) {
        std::cerr << output.error() << '\n';
        return 2;
    }
    auto roundtrip = t::parse<TomlConfig>(*output);
    if (!roundtrip || *roundtrip->count != 12 || roundtrip->numbers != value.numbers || roundtrip->nested.second != 8 || roundtrip->optional)
        return 3;
    auto errors = t::deserialize(value, "count = \"bad\"\nnumbers = [1, \"bad\"]\nlast = 99\n[nested]\nfirst = \"bad\"\nsecond = 9\n");
    if (errors || errors.error().find("count") == std::string::npos || errors.error().find("numbers") == std::string::npos
        || errors.error().find("nested") == std::string::npos || *value.count != 12 || value.numbers != std::vector<int>{1, 2} || value.last != 99
        || value.nested.first != 6 || value.nested.second != 9 || !std::holds_alternative<std::monostate>(value.choice))
        return 4;
    if (!t::deserialize(value, "choice = 2\n") || !std::holds_alternative<int>(value.choice)) return 5;
    if (!t::deserialize(value, "choice = \"2\"\n") || !std::holds_alternative<std::string>(value.choice)) return 6;
    if (!t::deserialize(value, "choice = true\n") || !std::holds_alternative<bool>(value.choice)) return 7;
    t::deserialization_options strict;
    strict.check_unknown_fields = true;
    auto bad                    = t::deserialize(value, "count = \"bad\"\nlast = 6\nunknown = 1\n", strict);
    if (bad || bad.error().find("unknown") == std::string::npos || bad.error().find("count") == std::string::npos || value.last != 6) return 8;
    t::deserialization_options missing;
    missing.check_missing_fields = true;
    if (t::deserialize(value, "count = 1\n", missing)) return 9;
    auto formatter = [](std::string_view key) { return "x_" + std::string(key); };
    auto formatted = t::serialize(value, formatter);
    if (!formatted || formatted->find("x_count") == std::string::npos || formatted->find("display-name") == std::string::npos
        || !t::parse<TomlConfig>(*formatted, formatter))
        return 10;
    TomlArrays arrays{
        {1, std::nullopt}
    };
    if (t::serialize(arrays)) return 11;
    auto dates = t::parse<TomlDates>("date = 1979-05-27\ntime = 07:32:00\nlocal = 1979-05-27T07:32:00\n"
                                     "offset = 1979-05-27T07:32:00Z\n");
    if (!dates) return 12;
    auto date_output = t::serialize(*dates);
    if (!date_output || !t::parse<TomlDates>(*date_output)) return 13;
    if (t::parse<TomlConfig>("count = 9223372036854775808\n") || t::parse<TomlConfig>("count = null\n")) return 14;
    auto precise           = t::parse<TomlPrecision>("number = 1.2345678901234567\ntime = 07:32:00.123456789\n");
    auto precise_output    = precise ? t::serialize(*precise) : std::expected<std::string, std::string>(std::unexpected(precise.error()));
    auto precise_roundtrip = precise_output ? t::parse<TomlPrecision>(*precise_output)
                                            : std::expected<TomlPrecision, std::string>(std::unexpected(precise_output.error()));
    if (!precise_roundtrip || precise_roundtrip->number != precise->number || precise_roundtrip->time != precise->time) return 17;
    if (t::parse<TomlPrecision>("number = 1.0\ntime = 07:32:00.1234567899\n")) return 20;
    for (double special :
         {std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN(), -0.0}) {
        auto special_output = t::serialize(TomlFloat{special});
        auto special_value =
            special_output ? t::parse<TomlFloat>(*special_output) : std::expected<TomlFloat, std::string>(std::unexpected(special_output.error()));
        if (!special_value
            || (std::isnan(special) ? !std::isnan(special_value->number)
                                    : special_value->number != special || std::signbit(special_value->number) != std::signbit(special)))
            return 27;
    }
    auto containers =
        t::parse<TomlContainers>("pair = [5, \"text\"]\nfixed = [1, 2]\nflags = [true, false]\nrepeated = 4\nlimited = 20\n[values]\na = 8\n");
    if (!containers || std::get<0>(containers->pair) != 5 || containers->fixed != std::array{1, 2}
        || containers->flags != std::vector<bool>{true, false} || containers->repeated.index() != 0 || *containers->limited != 10
        || containers->values["a"] != 8)
        return 18;
    auto containers_output = t::serialize(*containers);
    if (!containers_output || !t::parse<TomlContainers>(*containers_output)) return 19;
    TomlUnsigned unsigned_value{std::numeric_limits<std::uint64_t>::max()};
    if (t::serialize(unsigned_value) || t::deserialize(unsigned_value, "number = -1\n")
        || unsigned_value.number != std::numeric_limits<std::uint64_t>::max())
        return 21;
    auto wrapped_variant = t::parse<TomlVariantWrappers>("number = 123\n");
    if (!wrapped_variant || wrapped_variant->number.index() != 1) return 22;
    auto collision = [](std::string_view) { return "same"; };
    if (t::serialize(value, collision) || t::parse<TomlConfig>("", collision)) return 23;
    TomlIntegers             integer_types{1, 2, 3, 4};
    t::serialization_options numeric_enum;
    numeric_enum.enum_cast_prefer_string = false;
    auto integer_output                  = t::serialize(integer_types, numeric_enum);
    auto integer_roundtrip =
        integer_output ? t::parse<TomlIntegers>(*integer_output) : std::expected<TomlIntegers, std::string>(std::unexpected(integer_output.error()));
    if (!integer_roundtrip || integer_roundtrip->character != 1 || integer_roundtrip->wide != 2 || integer_roundtrip->utf16 != 3
        || integer_roundtrip->utf32 != 4 || integer_roundtrip->flag != TomlBoolEnum::on)
        return 24;
    auto annotated_list = t::serialize(TomlAnnotatedList{});
    if (!annotated_list || annotated_list->find("# list comment") == std::string::npos
        || annotated_list->find("# field comment") == std::string::npos)
        return 25;
    auto annotated_roundtrip = annotated_list ? t::parse<TomlAnnotatedList>(*annotated_list)
                                              : std::expected<TomlAnnotatedList, std::string>(std::unexpected(annotated_list.error()));
    if (!annotated_roundtrip || annotated_roundtrip->items.get_comments() != std::vector<std::string>{"list comment"}
        || annotated_roundtrip->items.storage().front().first.get_comments() != std::vector<std::string>{"field comment"})
        return 26;

    const std::filesystem::path path = "reflection-test.toml";
    if (std::filesystem::exists(path)) return 15;
    bool ok       = r::file_utils::write_file(path, "# from file\ncount = 4\n\"display-name\" = \"a\"\nnumbers = [1, 2]\n").has_value();
    value.numbers = {1, 2, 3};
    ok            = ok && t::save_file(value, path).has_value();
    auto saved    = r::file_utils::read_file(path);
    ok            = ok && saved && *saved && (**saved).find("# from file") != std::string::npos;
    ok            = ok && r::file_utils::write_file(path, "count = 4\n\"display-name\" = \"a\"\n").has_value();
    ok            = ok && t::save_file(value, path).has_value();
    saved         = r::file_utils::read_file(path);
    ok            = ok && saved && *saved && (**saved).find("default comment") == std::string::npos;
    constexpr std::string_view lost              = "count = 4\n# orphan\nunknown = 3\n";
    ok                                           = ok && r::file_utils::write_file(path, lost).has_value();
    ok                                           = ok && !t::save_file(value, path);
    saved                                        = r::file_utils::read_file(path);
    ok                                           = ok && saved && *saved && **saved == lost;
    constexpr std::string_view duplicate_comment = "# default comment\nunknown = 3\n";
    ok                                           = ok && r::file_utils::write_file(path, duplicate_comment).has_value() && !t::save_file(value, path);
    saved                                        = r::file_utils::read_file(path);
    ok                                           = ok && saved && *saved && **saved == duplicate_comment;
    ok              = ok && r::file_utils::write_file(path, "numbers = [\n # first\n 1,\n # second\n 2,\n]\n").has_value();
    value.numbers   = {1, 2, 3};
    auto list_saved = t::save_file(value, path);
    if (!list_saved) std::cerr << list_saved.error() << '\n';
    saved = r::file_utils::read_file(path);
    ok    = ok && list_saved && saved && *saved && (**saved).find("# first") != std::string::npos && (**saved).find("# second") != std::string::npos;
    TomlObjectList objects{{TomlInner{1, 8}}};
    ok                 = ok && r::file_utils::write_file(path, "[[items]]\n# field\nfirst = 1\nsecond = 2\n").has_value();
    auto objects_saved = t::save_file(objects, path);
    if (!objects_saved) std::cerr << objects_saved.error() << '\n';
    saved             = r::file_utils::read_file(path);
    ok                = ok && objects_saved && saved && *saved && (**saved).find("# field") != std::string::npos;
    ok                = ok && r::file_utils::write_file(path, "\"display-name\" = \"# not a comment\"\ncount = 4\n# footer\n").has_value();
    auto footer_saved = t::save_file(value, path);
    saved             = r::file_utils::read_file(path);
    ok                = ok && footer_saved && saved && *saved && (**saved).ends_with("# footer\n");
    ok                = ok && r::file_utils::write_file(path, "\"display-name\" = \"\"\"x\"\"\"\"\ncount = 4\n# multiline footer\n").has_value();
    footer_saved      = t::save_file(value, path);
    saved             = r::file_utils::read_file(path);
    ok                = ok && footer_saved && saved && *saved && (**saved).ends_with("# multiline footer\n");
    constexpr std::string_view invalid = "count = [invalid\n";
    ok                                 = ok && r::file_utils::write_file(path, invalid).has_value() && !t::save_file(value, path);
    saved                              = r::file_utils::read_file(path);
    ok                                 = ok && saved && *saved && **saved == invalid;
    t::load_options read_only;
    read_only.rewrite_condition = t::load_options::policy::never_rewrite;
    ok                          = ok && !t::load_file(value, path, read_only);
    saved                       = r::file_utils::read_file(path);
    ok                          = ok && saved && *saved && **saved == invalid;
    std::filesystem::remove(path);
    if (!ok) return 16;
    return 0;
}
