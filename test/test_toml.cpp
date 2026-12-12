// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include "sculk/reflection/toml/reflection.hpp"
#include "tests.hpp"

#include <iostream>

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

int test_toml() {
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
