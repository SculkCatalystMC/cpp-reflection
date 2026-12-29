// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include "sculk/reflection/properties/reflection.hpp"
#include "tests.hpp"
#include <concepts>
#include <iostream>

namespace p = sculk::reflection::properties;
namespace r = sculk::reflection;

static_assert(std::same_as<r::result_t<>, r::result_t<void>>);

struct CustomPropertiesValue {
    int number{};
};
template <>
struct sculk::reflection::properties::serializer<CustomPropertiesValue> {
    static std::string                          to_string(const CustomPropertiesValue& value) { return std::to_string(value.number); }
    static std::optional<CustomPropertiesValue> from_string(std::string_view text) {
        auto value = r::string_utils::str_to_num<int>(text);
        if (!value) return std::nullopt;
        return CustomPropertiesValue{*value};
    }
};
struct CustomPropertiesConfig {
    CustomPropertiesValue custom{7};
    int                   other{};
};

enum class PropertiesMode { fast, safe };
enum class PropertiesBool : bool { off, on };
struct BoolEnumConfig {
    PropertiesBool flag{PropertiesBool::on};
};
struct VariantConfig {
    std::variant<std::string, int>    text_first{0};
    std::variant<int, std::string>    number_first{0};
    std::variant<int, std::monostate> empty{0};
    std::variant<int, int>            repeated;
};
struct PropertiesListener {
    int  calls{};
    void call(int) { ++calls; }
};
struct PropertiesConfig {
    r::annotated<int, "default comment">           count{5};
    r::renamed<std::string, "display-name">        name{"example"};
    std::optional<std::string>                     optional{"old"};
    std::variant<std::monostate, int, std::string> choice{7};
    PropertiesMode                                 mode{PropertiesMode::fast};
    r::ranged<int, 1, 10>                          limit{2};
    r::dispatcher<int, PropertiesListener>         trigger{3};
    int                                            last{4};
};
struct PropertiesErrorPaths {
    r::renamed<std::int8_t, "a/~b"> number{7};
    int                             last{8};
};
struct PropertiesUnsigned {
    unsigned value{7};
};

int test_properties() {
    CustomPropertiesConfig custom{};
    auto                   custom_output = p::serialize(custom);
    if (!custom_output || custom_output->find("custom=7\n") == std::string::npos) return 24;
    if (!p::deserialize(custom, "custom=42\nother=3\n") || custom.custom.number != 42 || custom.other != 3) return 25;
    if (p::deserialize(custom, "custom=bad\nother=4\n") || custom.custom.number != 42 || custom.other != 4) return 26;
    constexpr std::string_view input = "# heading\ncount=12\n! display\n"
                                       "display-name : hello\\ world\noptional=\nchoice=42\nmode=safe\nlimit=20\ntrigger=9\nlast=11\n# tail\n";
    PropertiesConfig           value;
    auto                       parsed = p::deserialize(value, input);
    if (!parsed || *value.count != 12 || value.count.get_comments() != std::vector<std::string>{" heading"} || *value.name != "hello world"
        || value.optional || !std::holds_alternative<int>(value.choice) || std::get<int>(value.choice) != 42 || value.mode != PropertiesMode::safe
        || *value.limit != 10 || *value.trigger != 9 || value.trigger.listener().calls != 1 || value.last != 11)
        return 1;
    auto output = p::serialize(value);
    if (!output || output->find("optional=\n") == std::string::npos || output->find("choice=42\n") == std::string::npos
        || output->find("# heading\ncount=12\n") == std::string::npos)
        return 2;
    auto roundtrip = p::parse<PropertiesConfig>(*output);
    if (!roundtrip || *roundtrip->name != "hello world" || roundtrip->optional || std::get<int>(roundtrip->choice) != 42) return 3;
    auto errors = p::deserialize(value, "count=bad\ntrigger=bad\nlast=33\n");
    if (errors || errors.error().message().find("count") == std::string::npos || errors.error().message().find("trigger") == std::string::npos
        || *value.count != 12 || *value.trigger != 9 || value.trigger.listener().calls != 1 || value.last != 33
        || !std::holds_alternative<std::monostate>(value.choice))
        return 4;
    PropertiesErrorPaths error_paths;
    auto                 overflow = p::deserialize(error_paths, "a/~b=128\nlast=42\n");
    if (overflow || overflow.error().code() != r::error_code::value_out_of_range || overflow.error().details().size() != 1
        || overflow.error().details().front().path != "/a~1~0b" || *error_paths.number != 7 || error_paths.last != 42)
        return 27;
    auto invalid_number = p::deserialize(error_paths, "a/~b=bad\nlast=43\n");
    if (invalid_number || invalid_number.error().code() != r::error_code::invalid_value || *error_paths.number != 7 || error_paths.last != 43)
        return 28;
    PropertiesUnsigned unsigned_value;
    auto               negative_unsigned = p::deserialize(unsigned_value, "value=-1\n");
    auto               invalid_unsigned  = p::deserialize(unsigned_value, "value=--1\n");
    if (negative_unsigned || negative_unsigned.error().code() != r::error_code::value_out_of_range || invalid_unsigned
        || invalid_unsigned.error().code() != r::error_code::invalid_value || unsigned_value.value != 7)
        return 29;
    if (p::parse<PropertiesConfig>("count=\\u12xz\n") || p::parse<PropertiesConfig>("count=\\uD800\n")) return 5;
    auto unicode = p::parse<PropertiesConfig>("display-name=\\uD83D\\uDE00\\\n  x\n");
    if (!unicode || *unicode->name != "\xf0\x9f\x98\x80x") return 6;
    auto escaped = p::parse<PropertiesConfig>("display-name=\\ hello\\:world\n");
    if (!escaped || *escaped->name != " hello:world") return 7;
    auto eof_continuation = p::parse<PropertiesConfig>("display-name=ending\\");
    if (!eof_continuation || *eof_continuation->name != "ending") return 14;
    auto duplicate = p::parse<PropertiesConfig>("count=1\ncount=2\n");
    if (!duplicate || *duplicate->count != 2) return 15;
    auto inline_comment = p::parse<PropertiesConfig>("# field\r\ndisplay-name=value # literal\r\n");
    if (!inline_comment || *inline_comment->name != "value # literal") return 23;
    if (p::parse<PropertiesConfig>(std::string{"display-name="} + static_cast<char>(0xff))) return 16;
    PropertiesConfig invalid;
    *invalid.name = std::string(1, static_cast<char>(0xff));
    if (p::serialize(invalid)) return 17;
    p::serialization_options numeric_enum;
    numeric_enum.enum_cast_prefer_string = false;
    auto bool_enum                       = p::serialize(BoolEnumConfig{}, numeric_enum);
    auto bool_enum_read = bool_enum ? p::parse<BoolEnumConfig>(*bool_enum)
                                    : std::expected<BoolEnumConfig, std::string>(std::unexpected(std::string(bool_enum.error().message())));
    if (!bool_enum_read || bool_enum_read->flag != PropertiesBool::on) return 18;
    auto variants = p::parse<VariantConfig>("text_first=42\nnumber_first=42\nempty=\nrepeated=4\n");
    if (!variants || !std::holds_alternative<std::string>(variants->text_first) || !std::holds_alternative<int>(variants->number_first)
        || !std::holds_alternative<std::monostate>(variants->empty) || variants->repeated.index() != 0)
        return 20;
    auto bad_value = p::deserialize(value, "count=bad\n# changed\ntrigger=bad\nlast=45\n");
    if (bad_value || *value.count != 12 || value.count.get_comments() != std::vector<std::string>{" heading"}) return 21;
    auto collision = [](std::string_view) { return "same"; };
    if (p::serialize(value, collision) || p::parse<PropertiesConfig>("", collision)) return 22;
    p::deserialization_options strict;
    strict.check_unknown_fields = true;
    auto strict_result          = p::deserialize(value, "count=bad\nunknown=1\nlast=44\n", strict);
    if (strict_result || strict_result.error().message().find("unknown") == std::string::npos || value.last != 44) return 8;
    p::deserialization_options missing;
    missing.check_missing_fields = true;
    if (p::deserialize(value, "count=1\n", missing)) return 9;
    auto format    = [](std::string_view key) { return "x_" + std::string(key); };
    auto formatted = p::serialize(value, format);
    if (!formatted || formatted->find("x_count=") == std::string::npos || formatted->find("display-name=") == std::string::npos
        || !p::parse<PropertiesConfig>(*formatted, format))
        return 10;
    std::string buffer = "unchanged";
    if (!p::serialize(value, buffer) || buffer.find("display-name=") == std::string::npos) return 19;

    const std::filesystem::path path = "reflection-test.properties";
    if (std::filesystem::exists(path)) return 11;
    if (!r::file_utils::write_file(
            path,
            "# header\ncount=bad\n! name\n"
            "display-name=loaded\ntrigger=bad\nlast=66\nunknown=keep\n# tail\n"
        ))
        return 12;
    PropertiesConfig file_value;
    auto             loaded  = p::load_file(file_value, path);
    auto             content = r::file_utils::read_file(path);
    bool ok = !loaded && loaded.error().code() == r::error_code::conversion_error && loaded.error().message().find("count") != std::string::npos
           && loaded.error().message().find("trigger") != std::string::npos && content && *content
           && **content
                  == "# header\ncount=bad\n! name\n"
                     "display-name=loaded\ntrigger=bad\nlast=66\nunknown=keep\n# tail\n"
           && file_value.last == 66 && file_value.trigger.listener().calls == 0;
    ok      = ok && r::file_utils::write_file(path, "count=6\ndisplay-name=loaded\nunknown=keep\n# tail\n").has_value();
    ok      = ok && p::load_file(file_value, path).has_value() && file_value.count.get_comments().empty();
    *file_value.count = 8;
    ok                = ok && p::save_file(file_value, path).has_value();
    auto uncommented  = r::file_utils::read_file(path);
    ok                = ok && uncommented && *uncommented && (**uncommented).find("count=8\n") != std::string::npos
                     && (**uncommented).find("default comment") == std::string::npos && (**uncommented).find("# tail\n") != std::string::npos
                     && (**uncommented).find("unknown=keep\n") == std::string::npos;
    ok                = ok && r::file_utils::write_file(path, "# old comment\ncount=6\nunknown=keep\n# old tail\n").has_value();
    p::serialization_options replace_comments;
    replace_comments.keep_extra_comments = false;
    PropertiesConfig replacement_value;
    ok                     = ok && p::save_file(replacement_value, path, replace_comments).has_value();
    auto replaced_comments = r::file_utils::read_file(path);
    ok                     = ok && replaced_comments && *replaced_comments && (**replaced_comments).find("# old comment") == std::string::npos
                          && (**replaced_comments).find("# old tail") == std::string::npos
                          && (**replaced_comments).find("#default comment\ncount=5\n") != std::string::npos
                          && (**replaced_comments).find("unknown=keep\n") == std::string::npos;
    ok                     = ok && r::file_utils::write_file(path, "# original\ncount=\\uZZZZ\n").has_value();
    auto failed_save       = p::save_file(file_value, path);
    auto invalid_file      = r::file_utils::read_file(path);
    ok                     = ok && !failed_save && failed_save.error().code() == r::error_code::parse_error && invalid_file && *invalid_file
                          && **invalid_file == "# original\ncount=\\uZZZZ\n";
    ok                     = ok && p::save_file(replacement_value, path, replace_comments).has_value();
    auto replaced_invalid  = r::file_utils::read_file(path);
    ok                     = ok && replaced_invalid && *replaced_invalid && (**replaced_invalid).find("#default comment") != std::string::npos;
    ok                     = ok && r::file_utils::write_file(path, "count=\\uZZZZ\n").has_value();
    p::serialization_options ignore_comments;
    ignore_comments.ignore_comments = true;
    ok                              = ok && p::save_file(replacement_value, path, ignore_comments).has_value();
    auto ignored_invalid            = r::file_utils::read_file(path);
    ok                              = ok && ignored_invalid && *ignored_invalid && (**ignored_invalid).find('#') == std::string::npos;
    ok                              = ok && r::file_utils::write_file(path, "# first\ncount=1\n! second\ncount=2\n# tail\n").has_value();
    PropertiesConfig duplicates;
    auto             duplicate_load = p::load_file(duplicates, path);
    auto             duplicate_file = r::file_utils::read_file(path);
    ok                              = ok && duplicate_load && *duplicates.count == 2 && duplicate_file && *duplicate_file
                                   && **duplicate_file == "# first\ncount=1\n! second\ncount=2\n# tail\n";
    std::error_code ec;
    std::filesystem::remove(path, ec);
    if (!ok || ec) return 13;
    return 0;
}
