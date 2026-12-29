// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include "sculk/reflection/json/reflection.hpp"
#include "tests.hpp"
#include <algorithm>
#include <deque>
#include <filesystem>
#include <forward_list>
#include <functional>
#include <iostream>
#include <iterator>
#include <limits>
#include <list>
#include <set>
#include <type_traits>
#include <utility>
#include <valarray>

namespace r = sculk::reflection;
namespace j = sculk::reflection::json;

static_assert(std::is_same_v<r::result_t<>, std::expected<void, r::error_info>>);
static_assert(std::to_underlying(r::error_code::file_not_found) == 0x1001);
static_assert(std::to_underlying(r::error_code::parse_error) == 0x2001);
static_assert(std::to_underlying(r::error_code::comment_merge_error) == 0x4002);

enum class JsonColor { red, blue };
enum class JsonPermission : unsigned { read = 1, write = 2 };
enum class JsonByte : unsigned char { zero = 0 };
enum class JsonBool : bool { off = false, on = true };
template <>
struct r::enum_traits<JsonBool> : r::enum_defaults {
    static constexpr auto entries = std::array{
        std::pair{JsonBool::off, std::string_view{"off"}},
        std::pair{JsonBool::on,  std::string_view{"on"} }
    };
};
template <>
struct r::enum_traits<JsonColor> : r::enum_defaults {
    static constexpr auto entries = std::array{
        std::pair{JsonColor::red, std::string_view{"rouge"}}
    };
};
template <>
struct r::enum_traits<JsonPermission> : r::enum_defaults {
    static constexpr bool is_flags = true;
};
struct JsonChild {
    r::renamed<int, "child-id"> id{7};
};
struct JsonParent {
    r::renamed<int, "parent-id"> id{42};
    JsonChild                    child;
    JsonColor                    color{JsonColor::red};
    double                       ratio{1.5};
};
struct JsonContainers {
    std::vector<JsonChild>                          children;
    std::array<JsonColor, 2>                        colors;
    std::map<std::string, std::optional<JsonChild>> entries;
};
struct JsonEmpty {};
struct JsonPolicies {
    int                number{42};
    std::optional<int> optional{7};
};
struct JsonErrorAggregation {
    int                                                                              first{11};
    std::vector<int>                                                                 items{3, 4};
    int                                                                              last{33};
    std::variant<std::optional<int>, std::monostate, bool, int, double, std::string> choice{7};
};
struct JsonNestedErrors {
    struct Inner {
        int first{1};
        int second{2};
    } nested;
    std::tuple<int, int> pair{3, 4};
    int                  last{5};
};
struct JsonFormattedChild {
    int                           item_count{3};
    r::renamed<int, "fixed-name"> fixed{4};
    std::map<std::string, int>    values{
        {"untouched", 5}
    };
};
struct JsonFormatted {
    std::vector<JsonFormattedChild> nested{{}};
};
struct JsonEscapedKey {
    r::renamed<int, "a\"b">        quoted{3};
    r::renamed<int, "line\nbreak"> newline{4};
};
struct JsonEscapedPath {
    r::renamed<std::vector<int>, "a/b~c"> values;
};
struct JsonUnicodeKey {
    r::renamed<int, "key\xf0\x9f\x98\x80"> value{8};
};
struct JsonEmptyKey {
    r::renamed<int, ""> value{6};
};
struct JsonNulKey {
    r::renamed<int, "a\0b"> value{10};
};
struct JsonCustomField {
    int original{5};
};
struct JsonOrderingLeaf {
    int                    z{2};
    r::renamed<int, "a\""> alias{1};
};
struct JsonOrderingData {
    int                           z{9};
    std::vector<JsonOrderingLeaf> items{
        {2, 1},
        {4, 3}
    };
    std::map<std::string, int, std::greater<>> reverse{
        {"z", 2},
        {"a", 1}
    };
    std::tuple<JsonOrderingLeaf>                                     tuple{};
    std::unordered_map<std::string, std::optional<JsonOrderingLeaf>> unordered{
        {"z", JsonOrderingLeaf{}},
        {"a", std::nullopt      }
    };
};
struct JsonOrderingKeys {
    r::renamed<int, "!">  punctuation{1};
    r::renamed<int, "\n"> control{2};
    r::renamed<int, "">   empty{3};
};

struct JsonKey {
    std::string text{};
    auto        operator<=>(const JsonKey&) const = default;
};
struct JsonConvertibleKey {
    std::string text{};
    JsonConvertibleKey() = default;
    explicit JsonConvertibleKey(std::string value) : text(std::move(value)) {}
    explicit operator std::string() const { return text; }
    auto     operator<=>(const JsonConvertibleKey&) const = default;
};
template <>
struct j::serializer<JsonConvertibleKey> {
    static std::string                       to_string(const JsonConvertibleKey& key) { return "custom:" + key.text; }
    static std::optional<JsonConvertibleKey> from_string(std::string_view text) {
        if (!text.starts_with("custom:")) return std::nullopt;
        return JsonConvertibleKey{std::string(text.substr(7))};
    }
};
template <>
struct j::serializer<JsonKey> {
    static std::string            to_string(const JsonKey& key) { return key.text == "duplicate" ? "same" : key.text; }
    static std::optional<JsonKey> from_string(std::string_view text) {
        if (text == "invalid") return std::nullopt;
        if (text == "alias") return JsonKey{"same"};
        return JsonKey{std::string(text)};
    }
};
struct JsonCustomInt {
    int value{};
};
template <>
struct j::serializer<JsonCustomInt> {
    static std::int64_t                 to_signed(const JsonCustomInt& value) { return value.value; }
    static std::optional<JsonCustomInt> from_signed(std::int8_t value) {
        if (value < 0) return std::nullopt;
        return JsonCustomInt{value};
    }
};
struct JsonCustomArray {
    std::vector<int> values{};
};
template <>
struct j::serializer<JsonCustomArray> {
    static std::vector<int>               to_array(const JsonCustomArray& value) { return value.values; }
    static std::optional<JsonCustomArray> from_array(const std::vector<int>& value) { return JsonCustomArray{value}; }
};
struct JsonCustomNumber {
    std::string text{};
};
template <>
struct j::serializer<JsonCustomNumber> {
    static std::string                     to_any_number(const JsonCustomNumber& value) { return value.text; }
    static std::optional<JsonCustomNumber> from_any_number(std::string_view value) { return JsonCustomNumber{std::string(value)}; }
};
struct JsonListener {
    int  calls{};
    void call(int) { ++calls; }
};
struct JsonWrapped {
    r::annotated<int, "comment">     annotated{3};
    r::ranged<int, 0, 10>            ranged{5};
    r::dispatcher<int, JsonListener> dispatcher{4};
};

using JsonCustomizedAnnotation = r::annotated<int, "custom annotation">;
template <>
struct j::serializer<JsonCustomizedAnnotation> {
    static std::string                             to_string(const JsonCustomizedAnnotation& value) { return *value == 7 ? "seven" : "other"; }
    static std::optional<JsonCustomizedAnnotation> from_string(std::string_view value) {
        if (value != "seven") return std::nullopt;
        return JsonCustomizedAnnotation{7};
    }
};
using JsonCustomizedRange = r::ranged<int, 0, 11>;
template <>
struct j::serializer<JsonCustomizedRange> {
    static int                                to_signed(const JsonCustomizedRange& value) { return *value + 100; }
    static std::optional<JsonCustomizedRange> from_signed(int value) {
        if (value < 100 || value > 111) return std::nullopt;
        return JsonCustomizedRange{value - 100};
    }
};
struct JsonCustomListener {
    int  calls{};
    void call(int) { ++calls; }
};
using JsonCustomizedDispatcher = r::dispatcher<int, JsonCustomListener>;
template <>
struct j::serializer<JsonCustomizedDispatcher> {
    static std::string                             to_string(const JsonCustomizedDispatcher& value) { return *value == 7 ? "seven" : "other"; }
    static std::optional<JsonCustomizedDispatcher> from_string(std::string_view value) {
        if (value != "seven") return std::nullopt;
        return JsonCustomizedDispatcher{7};
    }
};
class JsonEmplaceMap {
    std::map<int, std::string> entries_{};

public:
    using key_type    = int;
    using mapped_type = std::string;
    using value_type  = std::map<int, std::string>::value_type;
    auto               begin() { return entries_.begin(); }
    auto               end() { return entries_.end(); }
    [[nodiscard]] auto begin() const { return entries_.begin(); }
    [[nodiscard]] auto end() const { return entries_.end(); }
    void               clear() { entries_.clear(); }
    auto               emplace(int key, std::string value) { return entries_.emplace(key, std::move(value)); }
    bool               operator==(const JsonEmplaceMap&) const = default;
};

int test_json() {
    static_assert(!j::detail::associative<std::multimap<int, int>>);
    auto forward_list  = j::parse<std::forward_list<int>>("[1,2,3]");
    auto forward_json  = forward_list ? j::serialize(*forward_list) : std::expected<std::string, std::string>{std::unexpected("invalid")};
    auto valarray      = j::parse<std::valarray<int>>("[1,2,3]");
    auto valarray_json = valarray ? j::serialize(*valarray) : std::expected<std::string, std::string>{std::unexpected("invalid")};
    std::valarray<int>       unchanged_valarray{8, 9};
    const std::array<int, 3> expected_valarray{1, 2, 3};
    const std::array<int, 2> expected_unchanged{8, 9};
    if (!forward_list || *forward_list != std::forward_list<int>{1, 2, 3} || !forward_json || *forward_json != "[1,2,3]" || !valarray
        || valarray->size() != expected_valarray.size() || !std::equal(std::begin(*valarray), std::end(*valarray), expected_valarray.begin())
        || !valarray_json || *valarray_json != "[1,2,3]" || j::deserialize(unchanged_valarray, "[1,\"bad\"]")
        || unchanged_valarray.size() != expected_unchanged.size()
        || !std::equal(std::begin(unchanged_valarray), std::end(unchanged_valarray), expected_unchanged.begin()))
        return 217;
    std::map<JsonConvertibleKey, int> convertible_keys{
        {JsonConvertibleKey{"name"}, 7}
    };
    auto convertible_json = j::serialize(convertible_keys);
    auto convertible_read = convertible_json ? j::parse<decltype(convertible_keys)>(*convertible_json)
                                             : std::expected<decltype(convertible_keys), std::string>{std::unexpected("invalid")};
    if (!convertible_json || *convertible_json != R"({"custom:name":7})" || !convertible_read || *convertible_read != convertible_keys) return 218;

    JsonEmplaceMap custom_map{};
    custom_map.emplace(9, "old");
    if (!j::deserialize(custom_map, R"({"1":"one","2":"two"})")) return 215;
    auto custom_map_json = j::serialize<true>(custom_map);
    auto custom_map_roundtrip =
        custom_map_json ? j::parse<JsonEmplaceMap>(*custom_map_json) : std::expected<JsonEmplaceMap, std::string>{std::unexpected("invalid")};
    if (!custom_map_json || *custom_map_json != R"({"1":"one","2":"two"})" || !custom_map_roundtrip || *custom_map_roundtrip != custom_map
        || j::deserialize(custom_map, R"({"1":"one","01":"duplicate"})") || *custom_map_roundtrip != custom_map
        || j::deserialize(custom_map, R"({"3":false})") || *custom_map_roundtrip != custom_map)
        return 216;
    std::map<JsonBool, int> enum_bool_keys{
        {JsonBool::off, 1},
        {JsonBool::on,  2}
    };
    auto enum_bool_json      = j::serialize(enum_bool_keys);
    auto enum_bool_roundtrip = enum_bool_json ? j::parse<decltype(enum_bool_keys)>(*enum_bool_json)
                                              : std::expected<decltype(enum_bool_keys), std::string>{std::unexpected("invalid")};
    auto enum_bool_numeric   = j::parse<decltype(enum_bool_keys)>(R"({"0":1,"1":2})");
    if (!enum_bool_roundtrip || *enum_bool_roundtrip != enum_bool_keys || !enum_bool_numeric || *enum_bool_numeric != enum_bool_keys
        || j::parse<decltype(enum_bool_keys)>(R"({"2":1})") || j::parse<decltype(enum_bool_keys)>(R"({"off":1,"0":2})"))
        return 214;
    std::map<int, std::string> integer_keys{
        {-2, "minus"},
        {1,  "one"  },
        {10, "ten"  }
    };
    auto integer_json      = j::serialize<true>(integer_keys);
    auto integer_roundtrip = integer_json ? j::parse<decltype(integer_keys)>(*integer_json)
                                          : std::expected<decltype(integer_keys), std::string>{std::unexpected("invalid")};
    if (!integer_json || *integer_json != R"({"-2":"minus","1":"one","10":"ten"})" || !integer_roundtrip || *integer_roundtrip != integer_keys)
        return 208;
    auto old_integer_keys = integer_keys;
    if (j::deserialize(integer_keys, R"({"not-an-int":"x"})") || integer_keys != old_integer_keys
        || j::parse<decltype(integer_keys)>(R"({"2147483648":"x"})") || j::parse<decltype(integer_keys)>(R"({"1":"x","01":"y"})")
        || j::parse<decltype(integer_keys)>(R"({"0":"x","-0":"y"})"))
        return 209;
    auto boolean_keys = j::parse<std::map<bool, int>>(R"({"true":1,"false":2})");
    auto boolean_json = boolean_keys ? j::serialize<true>(*boolean_keys) : std::expected<std::string, std::string>{std::unexpected("invalid")};
    if (!boolean_json || *boolean_json != R"({"false":2,"true":1})" || j::parse<std::map<bool, int>>(R"({"1":1})")) return 210;
    std::map<double, int> floating_keys{
        {-1.25, 1},
        {0.5,   2}
    };
    auto floating_json      = j::serialize(floating_keys);
    auto floating_roundtrip = floating_json ? j::parse<decltype(floating_keys)>(*floating_json)
                                            : std::expected<decltype(floating_keys), std::string>{std::unexpected("invalid")};
    if (!floating_roundtrip || *floating_roundtrip != floating_keys || j::parse<decltype(floating_keys)>(R"({"nan":1})")
        || j::parse<decltype(floating_keys)>(R"({"1e9999":1})") || j::parse<decltype(floating_keys)>(R"({"1":1,"1.0":2})")
        || j::serialize(
            std::map<double, int>{
                {std::numeric_limits<double>::infinity(), 1}
    }
        ))
        return 211;
    JsonCustomizedAnnotation customized{3};
    auto                     custom_annotation_json = j::serialize(customized);
    if (!custom_annotation_json || *custom_annotation_json != R"("other")" || !j::deserialize(customized, R"("seven")") || *customized != 7
        || j::deserialize(customized, "7"))
        return 212;
    JsonCustomizedRange      custom_range{3};
    auto                     range_json = j::serialize(custom_range);
    JsonCustomizedDispatcher custom_dispatcher{3};
    auto                     dispatcher_json = j::serialize(custom_dispatcher);
    if (!range_json || *range_json != "103" || !j::deserialize(custom_range, "107") || *custom_range != 7 || !dispatcher_json
        || *dispatcher_json != R"("other")" || !j::deserialize(custom_dispatcher, R"("seven")") || *custom_dispatcher != 7
        || custom_dispatcher.listener().calls != 0)
        return 213;
    JsonWrapped wrapped{};
    wrapped.annotated.add_comment("user");
    if (!j::deserialize(wrapped, R"({"annotated":6,"ranged":15,"dispatcher":8})") || *wrapped.annotated != 6 || *wrapped.ranged != 10
        || *wrapped.dispatcher != 8 || wrapped.dispatcher.listener().calls != 1 || wrapped.annotated.get_comments().size() != 2)
        return 200;
    auto wrapped_json = j::serialize(wrapped);
    if (!wrapped_json || *wrapped_json != R"({"annotated":6,"ranged":10,"dispatcher":8})") return 207;
    std::list<int> list{7, 8};
    if (!j::deserialize(list, "[1,2,3]") || list != std::list<int>{1, 2, 3} || j::deserialize(list, "[4,\"bad\"]") || list != std::list<int>{1, 2, 3})
        return 201;
    auto deque    = j::parse<std::deque<int>>("[3,4]");
    auto set      = j::parse<std::set<int>>("[3,1,3]");
    auto set_json = set ? j::serialize(*set) : std::expected<std::string, std::string>{std::unexpected("invalid")};
    if (!deque || *deque != std::deque<int>{3, 4} || !set_json || *set_json != "[1,3]") return 202;
    std::string output = "previous value";
    if (!j::serialize(*deque, output) || output != "[3,4]") return 214;
    output = "previous value";
    if (j::serialize(std::string(1, static_cast<char>(0xff)), output) || output != "previous value") return 215;
    std::map<JsonColor, int> colors{
        {JsonColor::red,             2},
        {static_cast<JsonColor>(77), 3}
    };
    auto colors_json = j::serialize<true>(colors);
    auto colors_back =
        colors_json ? j::parse<decltype(colors)>(*colors_json) : std::expected<decltype(colors), std::string>{std::unexpected("invalid")};
    if (!colors_back || *colors_back != colors || j::parse<decltype(colors)>(R"({"rouge":1,"red":2})")) return 203;
    std::map<JsonKey, int> keys{
        {{"same"},      1},
        {{"duplicate"}, 2}
    };
    if (j::serialize(keys) || j::parse<decltype(keys)>(R"({"same":1,"alias":2})") || j::parse<decltype(keys)>(R"({"invalid":1})")) return 204;
    JsonCustomInt custom{5};
    if (!j::deserialize(custom, "12") || custom.value != 12 || j::deserialize(custom, "128") || j::deserialize(custom, "-1") || custom.value != 12)
        return 205;
    auto custom_json   = j::serialize(custom);
    auto custom_array  = j::parse<JsonCustomArray>("[1,2]");
    auto array_json    = custom_array ? j::serialize(*custom_array) : std::expected<std::string, std::string>{std::unexpected("invalid")};
    auto custom_number = j::parse<JsonCustomNumber>("123456789012345678901234567890");
    auto number_json   = custom_number ? j::serialize(*custom_number) : std::expected<std::string, std::string>{std::unexpected("invalid")};
    if (!custom_json || *custom_json != "12" || !array_json || *array_json != "[1,2]" || !number_json
        || *number_json != "123456789012345678901234567890" || j::serialize(JsonCustomNumber{"01"}) || j::parse<JsonCustomNumber>("true"))
        return 206;
    JsonErrorAggregation errors;
    auto                 error_result = j::deserialize(errors, R"({"first":"bad","items":[1,"bad"],"last":99,"choice":null})");
    if (error_result || error_result.error().message().find("first") == std::string::npos
        || error_result.error().message().find("items") == std::string::npos || error_result.error().code() != r::error_code::conversion_error
        || error_result.error().details().size() != 2 || error_result.error().details().front().code != r::error_code::type_mismatch
        || error_result.error().details().front().path != "/first" || error_result.error().details().back().code != r::error_code::type_mismatch
        || error_result.error().details().back().path != "/items/1" || errors.first != 11 || errors.items != std::vector<int>{3, 4}
        || errors.last != 99 || !std::holds_alternative<std::monostate>(errors.choice))
        return 101;
    j::deserialization_options strict_errors;
    strict_errors.check_unknown_fields = true;
    auto strict_error_result           = j::deserialize(errors, R"({"first":"bad","unknown":1,"items":[1,"bad"],"last":101})", strict_errors);
    if (strict_error_result || strict_error_result.error().message().find("first") == std::string::npos
        || strict_error_result.error().message().find("unknown") == std::string::npos
        || strict_error_result.error().message().find("items") == std::string::npos || strict_error_result.error().details().empty()
        || strict_error_result.error().details().back().code != r::error_code::unknown_field
        || strict_error_result.error().details().back().path != "/unknown" || errors.last != 101)
        return 116;
    j::deserialization_options strict_missing;
    strict_missing.check_missing_fields = true;
    strict_missing.check_unknown_fields = true;
    auto strict_missing_result          = j::deserialize(errors, R"({"extra":1})", strict_missing);
    if (strict_missing_result || strict_missing_result.error().code() != r::error_code::conversion_error
        || strict_missing_result.error().details().size() != 4 || strict_missing_result.error().details().front().code != r::error_code::missing_field
        || strict_missing_result.error().details().front().path != "/first"
        || std::next(strict_missing_result.error().details().begin())->path != "/items"
        || std::next(strict_missing_result.error().details().begin(), 2)->path != "/last"
        || strict_missing_result.error().details().back().code != r::error_code::unknown_field
        || strict_missing_result.error().details().back().path != "/extra")
        return 118;
    if (!j::deserialize(errors, R"({"choice":2.5})") || !std::holds_alternative<double>(errors.choice)) return 102;
    if (!j::deserialize(errors, R"({"choice":2})") || !std::holds_alternative<int>(errors.choice)) return 103;
    if (!j::deserialize(errors, R"({"choice":"text"})") || !std::holds_alternative<std::string>(errors.choice)) return 104;
    if (!j::deserialize(errors, "{}") || !std::holds_alternative<std::monostate>(errors.choice)) return 105;
    auto empty_variant = j::serialize(errors);
    if (!empty_variant || empty_variant->find("choice") != std::string::npos) return 106;
    j::serialization_options variant_keep;
    variant_keep.keep_null = true;
    auto kept_variant      = j::serialize(errors, variant_keep);
    if (!kept_variant || kept_variant->find(R"("choice":null)") == std::string::npos) return 107;
    JsonNestedErrors nested_errors;
    auto             nested_result = j::deserialize(nested_errors, R"({"nested":{"first":"bad","second":8},"pair":[10,"bad"],"last":9})");
    if (nested_result || nested_result.error().message().find("nested") == std::string::npos
        || nested_result.error().message().find("pair") == std::string::npos || nested_result.error().details().size() != 2
        || nested_result.error().details().front().path != "/nested/first" || nested_result.error().details().back().path != "/pair/1"
        || nested_errors.nested.first != 1 || nested_errors.nested.second != 8 || nested_errors.pair != std::tuple{3, 4} || nested_errors.last != 9)
        return 108;
    JsonEscapedPath escaped_path;
    auto            escaped_path_result = j::deserialize(escaped_path, R"({"a/b~c":[1,"bad"]})");
    if (escaped_path_result || escaped_path_result.error().details().size() != 1
        || escaped_path_result.error().details().front().code != r::error_code::type_mismatch
        || escaped_path_result.error().details().front().path != "/a~1b~0c/1")
        return 117;
    using Mixed           = std::variant<std::string, double, int, bool, std::monostate>;
    auto integer_variant  = j::parse<Mixed>("3");
    auto floating_variant = j::parse<Mixed>("3.5");
    auto boolean_variant  = j::parse<Mixed>("true");
    auto null_variant     = j::parse<Mixed>("null");
    auto string_variant   = j::parse<Mixed>(R"("3")");
    if (!integer_variant || !std::holds_alternative<int>(*integer_variant) || !floating_variant || !std::holds_alternative<double>(*floating_variant)
        || !boolean_variant || !std::holds_alternative<bool>(*boolean_variant) || !null_variant
        || !std::holds_alternative<std::monostate>(*null_variant) || !string_variant || !std::holds_alternative<std::string>(*string_variant))
        return 109;
    auto array_variant = j::parse<std::vector<Mixed>>(R"([null,1,"1"])");
    auto map_variant   = j::parse<std::map<std::string, Mixed>>(R"({"empty":null,"number":3})");
    if (!array_variant || array_variant->size() != 3 || !std::holds_alternative<std::monostate>(array_variant->front()) || !map_variant
        || !map_variant->contains("empty") || !std::holds_alternative<std::monostate>(map_variant->at("empty")))
        return 110;
    auto map_kept = j::serialize(*map_variant, variant_keep);
    if (!map_kept || map_kept->find(R"("empty":null)") == std::string::npos) return 111;
    j::deserialization_options missing_strict;
    missing_strict.check_missing_fields = true;
    Mixed                only_null      = 3;
    JsonErrorAggregation strict_value;
    auto                 strict_result = j::deserialize(strict_value, R"({"first":1,"items":[],"last":2})", missing_strict);
    if (!strict_result || !std::holds_alternative<std::monostate>(strict_value.choice)) return 112;
    if (j::deserialize(only_null, "[1,]") || j::deserialize(errors, R"({"first":{"bad":[1,]},"last":12})")) return 113;
    auto repeated      = j::parse<std::variant<int, int>>("4");
    auto repeated_null = j::parse<std::variant<std::monostate, std::monostate>>("null");
    if (!repeated || repeated->index() != 0 || !repeated_null || repeated_null->index() != 0 || j::parse<Mixed>("1 true") || j::parse<Mixed>("truex"))
        return 115;
    JsonParent original{};
    auto       encoded = j::serialize(original);
    if (!encoded) {
        std::cerr << encoded.error().message() << '\n';
        return 1;
    }
    if (*encoded != R"({"parent-id":42,"child":{"child-id":7},"color":0,"ratio":1.5})") return 2;
    auto default_order = j::serialize(JsonOrderingLeaf{});
    auto sorted_order  = j::serialize<true>(JsonOrderingLeaf{});
    if (!default_order || *default_order != R"({"z":2,"a\"":1})" || !sorted_order || *sorted_order != R"({"a\"":1,"z":2})") return 42;
    auto sorted_data = j::serialize<true>(JsonOrderingData{});
    if (
        !sorted_data
        || *sorted_data
               != R"({"items":[{"a\"":1,"z":2},{"a\"":3,"z":4}],"reverse":{"a":1,"z":2},"tuple":[{"a\"":1,"z":2}],"unordered":{"z":{"a\"":1,"z":2}},"z":9})"
    )
        return 43;
    auto sorted_keys = j::serialize<true>(JsonOrderingKeys{});
    if (!sorted_keys || *sorted_keys != R"({"":3,"\n":2,"!":1})") return 44;
    std::map<std::string, int, std::greater<>> prefix_keys{
        {"a",                   1},
        {std::string{"a\0", 2}, 2},
        {"",                    3}
    };
    auto default_map = j::serialize(prefix_keys);
    auto sorted_map  = j::serialize<true>(prefix_keys);
    if (!default_map || *default_map != R"({"a\u0000":2,"a":1,"":3})" || !sorted_map || *sorted_map != R"({"":3,"a":1,"a\u0000":2})") return 47;
    auto sorted_empty     = j::serialize<true>(JsonEmpty{});
    auto sorted_empty_map = j::serialize<true>(std::map<std::string, int>{});
    if (!sorted_empty || *sorted_empty != "{}" || !sorted_empty_map || *sorted_empty_map != "{}"
        || j::serialize<true>(std::numeric_limits<double>::infinity()))
        return 45;
    std::string sorted_buffer;
    if (!j::serialize<true>(JsonOrderingData{}, sorted_buffer) || sorted_buffer != *sorted_data) return 46;
    auto missing = j::parse<JsonPolicies>(R"({"number":null,"extra":{"a":1}})");
    if (!missing || missing->number != 42 || missing->optional) return 50;
    auto explicit_null = j::parse<JsonPolicies>(R"({"optional":null})");
    if (!explicit_null || explicit_null->optional) return 51;
    j::deserialization_options strict;
    strict.check_unknown_fields = true;
    if (j::parse<JsonPolicies>(R"({"extra":1})", strict)) return 52;
    auto omitted = j::serialize(*missing);
    if (!omitted || *omitted != R"({"number":42})") return 53;
    j::serialization_options keep;
    keep.keep_null = true;
    auto retained  = j::serialize(*missing, keep);
    if (!retained || *retained != R"({"number":42,"optional":null})") return 54;
    keep.indent = 2;
    auto pretty = j::serialize(JsonPolicies{42, {}}, keep);
    if (!pretty || *pretty != "{\n  \"number\": 42,\n  \"optional\": null\n}") return 56;
    keep.ensure_ascii = true;
    auto unicode      = j::serialize(std::string{"\xf0\x9f\x98\x80"}, keep);
    if (!unicode || *unicode != R"("\ud83d\ude00")") return 57;
    auto nested = j::serialize(
        std::vector<std::vector<std::string>>{
            {"a,\"b", "\xc3\xa9"},
            {}
    },
        keep
    );
    if (!nested || *nested != "[\n  [\n    \"a,\\\"b\",\n    \"\\u00e9\"\n  ],\n  []\n]") return 60;
    j::serialization_options enum_names;
    enum_names.enum_cast_prefer_string = true;
    auto named                         = j::serialize(JsonColor::red, enum_names);
    if (!named || *named != R"("rouge")") return 58;
    j::deserialization_options enum_case;
    enum_case.enum_cast_case_sensitive = true;
    if (j::parse<JsonColor>(R"("ROUGE")", enum_case)) return 59;
    if (j::parse<JsonPolicies>(R"({"extra":[1,]})") || j::parse<std::map<std::string, std::optional<int>>>(R"({"a":null,"a":1})")) return 55;
    if (!j::parse<JsonPolicies>(R"({"extra":{"large":[1e1000,123456789012345678901234567890]}})")
        || j::parse<JsonPolicies>(R"({"extra":{"large":[01]}})") || j::parse<JsonPolicies>(R"({"extra":{"large":[1e+]}})"))
        return 63;
    auto formatter = [](std::string_view name) { return "x_" + std::string(name); };
    auto formatted = j::serialize<true>(JsonFormatted{}, formatter);
    if (!formatted || *formatted != R"({"x_nested":[{"fixed-name":4,"x_item_count":3,"x_values":{"untouched":5}}]})") return 64;
    auto formatted_read = j::parse<JsonFormatted>(*formatted, formatter);
    if (!formatted_read || formatted_read->nested.size() != 1 || formatted_read->nested.front().item_count != 3
        || *formatted_read->nested.front().fixed != 4 || formatted_read->nested.front().values.at("untouched") != 5)
        return 65;
    auto collision = [](std::string_view) { return "fixed-name"; };
    if (j::serialize(JsonFormattedChild{}, collision) || j::parse<JsonFormattedChild>("{}", collision)) return 66;
    auto decoded = j::parse<JsonParent>(*encoded);
    if (!decoded) {
        std::cerr << decoded.error().message() << '\n';
        return 3;
    }
    if (*decoded->id != 42 || *decoded->child.id != 7 || decoded->color != JsonColor::red) return 4;
    if (j::deserialize(original, R"({"parent-id":1} trailing)")) return 5;
    JsonContainers data{
        {JsonChild{11},          JsonChild{12}          },
        {JsonColor::red,         JsonColor::blue        },
        {{"one", JsonChild{13}}, {"empty", std::nullopt}}
    };
    auto encoded_data = j::serialize(data);
    if (!encoded_data) {
        std::cerr << encoded_data.error().message() << '\n';
        return 6;
    }
    auto decoded_data = j::parse<JsonContainers>(*encoded_data);
    if (!decoded_data) {
        std::cerr << decoded_data.error().message() << '\n';
        return 7;
    }
    const auto one         = decoded_data->entries.find("one");
    const auto empty_entry = decoded_data->entries.find("empty");
    if (decoded_data->children.size() != 2 || *decoded_data->children.at(1).id != 12 || decoded_data->colors.front() != JsonColor::red
        || one == decoded_data->entries.end() || !one->second || *one->second->id != 13
        || (empty_entry != decoded_data->entries.end() && empty_entry->second))
        return 8;
    if (j::parse<std::vector<int>>("[1,]") || j::parse<std::array<int, 2>>("[1]") || j::parse<std::map<std::string, int>>(R"({"a":1,"a":2})"))
        return 9;
    if (j::serialize(std::numeric_limits<double>::infinity())) return 10;
    for (std::string_view invalid : {"", "[", "[1", "[1,]", "[1,,2]", "[1] trailing", "/*comment*/[1]", "[01]", "[+1]", "[1.]", "[NaN]"}) {
        if (j::parse<std::vector<double>>(invalid)) {
            std::cerr << "invalid JSON accepted: " << invalid << '\n';
            return 11;
        }
    }
    std::string invalid_utf8{"\xC0\xAF", 2};
    if (j::serialize(invalid_utf8) || j::parse<std::string>("\"" + invalid_utf8 + "\"") || j::parse<JsonParent>("{\"" + invalid_utf8 + "\":1}"))
        return 12;
    auto root_enum   = j::parse<JsonColor>(R"("rouge")");
    auto number_enum = j::parse<JsonColor>("1");
    if (!root_enum || *root_enum != JsonColor::red || !number_enum || *number_enum != JsonColor::blue) return 13;
    using Tuple = std::tuple<JsonChild, JsonColor, std::vector<bool>>;
    Tuple tuple{
        JsonChild{9},
        JsonColor::red,
        {true, false}
    };
    auto tuple_json = j::serialize(tuple);
    if (!tuple_json) {
        std::cerr << tuple_json.error().message() << '\n';
        return 14;
    }
    auto tuple_read = j::parse<Tuple>(*tuple_json);
    if (!tuple_read) {
        std::cerr << tuple_read.error().message() << '\n';
        return 15;
    }
    if (*std::get<0>(*tuple_read).id != 9 || std::get<1>(*tuple_read) != JsonColor::red || std::get<2>(*tuple_read) != std::get<2>(tuple)) return 16;
    for (std::string_view invalid : {R"({"parent-id":1,})", R"({"parent-id":1}//comment)", R"({"parent-id":1} false)"}) {
        if (j::parse<JsonParent>(invalid)) {
            std::cerr << "invalid object accepted: " << invalid << '\n';
            return 17;
        }
    }
    if (j::parse<std::string>("\"line\nbreak\"") || j::parse<std::string>(R"("\uD800")") || j::parse<double>("1e9999") || j::parse<double>("1."))
        return 18;
    if (j::parse<JsonParent>("{\"bad\nkey\":1}") || j::parse<JsonParent>(R"({"bad\q":1})")) return 40;
    auto escaped = j::serialize(std::string{"line\nbreak"});
    if (!escaped || *escaped != R"("line\nbreak")") return 19;
    auto empty = j::parse<std::optional<int>>("null");
    if (!empty || *empty) return 20;
    std::string buffer = "previous value";
    if (!j::serialize(data, buffer) || buffer != *encoded_data) return 21;
    auto empty_struct = j::parse<JsonEmpty>("{}");
    auto empty_string = j::serialize(JsonEmpty{});
    if (!empty_struct || !empty_string || *empty_string != "{}") return 22;
    if (j::parse<std::vector<int>>("[999999999999999999999]") || j::parse<std::map<std::string, int>>(R"({"key":1,})")
        || j::parse<JsonParent>(R"({"unknown":1})", strict))
        return 23;
    auto duplicate_map = j::parse<std::map<std::string, int>>(R"({"a":1,"a":2})");
    if (duplicate_map || duplicate_map.error().details().size() != 1 || duplicate_map.error().details().front().code != r::error_code::duplicate_key
        || duplicate_map.error().details().front().path != "/a")
        return 119;
    std::unordered_map<std::string, std::vector<JsonChild>> mapping{
        {"x", {JsonChild{19}}}
    };
    auto map_json = j::serialize(mapping);
    if (!map_json) return 24;
    auto map_result = j::parse<decltype(mapping)>(*map_json);
    if (!map_result || !map_result->contains("x") || map_result->at("x").empty() || *map_result->at("x").front().id != 19) return 25;
    auto key_json = j::serialize(JsonEscapedKey{});
    if (!key_json) {
        std::cerr << key_json.error().message() << '\n';
        return 26;
    }
    auto key_result = j::parse<JsonEscapedKey>(*key_json);
    if (!key_result || *key_result->quoted != 3 || *key_result->newline != 4) {
        std::cerr << "invalid key output: " << *key_json << '\n';
        return 27;
    }
    auto escaped_name = j::parse<JsonParent>(R"({"parent-\u0069d":5})");
    if (!escaped_name) {
        std::cerr << escaped_name.error().message() << '\n';
        return 28;
    }
    if (*escaped_name->id != 5) return 28;
    auto unicode_key = j::parse<JsonUnicodeKey>(R"({"key\ud83d\ude00":8})");
    auto empty_key   = j::parse<JsonEmptyKey>(R"({"":6})");
    auto nul_key     = j::parse<JsonNulKey>(R"({"a\u0000b":10})");
    auto nul_encoded = j::serialize(JsonNulKey{});
    if (!unicode_key || *unicode_key->value != 8 || !empty_key || *empty_key->value != 6 || !nul_key || *nul_key->value != 10 || !nul_encoded
        || !j::parse<JsonNulKey>(*nul_encoded))
        return 32;
    auto reflection_meta = j::serialize(JsonCustomField{});
    if (!reflection_meta || *reflection_meta != R"({"original":5})") return 33;
    const std::filesystem::path path = "reflection-test-pure-json.json";
    if (std::filesystem::exists(path)) return 29;
    auto saved = j::save_file(data, path);
    if (!saved) {
        std::cerr << saved.error().message() << '\n';
        return 30;
    }
    JsonContainers  loaded{};
    auto            loaded_result        = j::load_file(loaded, path);
    auto            sorted_saved         = j::save_file<true>(data, path);
    auto            sorted_file          = r::file_utils::read_file(path);
    auto            expected_sorted_file = j::serialize<true>(data);
    std::error_code ec;
    std::filesystem::remove(path, ec);
    if (ec || !loaded_result || loaded.children.size() != 2 || *loaded.children.front().id != 11 || !sorted_saved || !sorted_file || !*sorted_file
        || !expected_sorted_file || **sorted_file != *expected_sorted_file)
        return 31;
    JsonPolicies file_value;
    auto         encoded_file = j::serialize(file_value);
    if (!encoded_file || !r::file_utils::write_file(path, *encoded_file)) return 61;
    auto original_file     = r::file_utils::read_file(path);
    bool file_ok           = original_file && *original_file;
    file_value.number      = 99;
    file_ok                = file_ok && j::load_file(file_value, path).has_value() && file_value.number == 42;
    auto unchanged         = r::file_utils::read_file(path);
    file_ok                = file_ok && unchanged && *unchanged && original_file && *original_file && **unchanged == **original_file;
    file_ok                = file_ok && r::file_utils::write_file(path, "{").has_value();
    auto invalid_read      = j::load_file(file_value, path, formatter);
    auto preserved_invalid = r::file_utils::read_file(path);
    file_ok = file_ok && !invalid_read && invalid_read.error().code() == r::error_code::parse_error && preserved_invalid && *preserved_invalid
           && **preserved_invalid == "{";
    auto missing_read  = j::load_file(file_value, path / "missing", formatter);
    file_ok            = file_ok && !missing_read && missing_read.error().code() == r::error_code::file_not_found;
    auto write_error   = j::save_file(file_value, path / "child", formatter);
    file_ok            = file_ok && !write_error && write_error.error().code() == r::error_code::file_write_failed;
    double non_finite  = std::numeric_limits<double>::infinity();
    auto   failed_save = j::save_file(non_finite, path, formatter);
    file_ok = file_ok && !failed_save && failed_save.error().code() == r::error_code::serialization_error && !failed_save.error().message().empty();
    file_ok = file_ok && r::file_utils::write_file(path, "").has_value();
    auto empty_read = j::load_file(file_value, path, formatter);
    file_ok         = file_ok && !empty_read && empty_read.error().code() == r::error_code::parse_error;
    file_ok         = file_ok && r::file_utils::write_file(path, R"({"first":"bad","items":[1,"bad"],"last":99})").has_value();
    auto                 before_conversion_failure = r::file_utils::read_file(path);
    JsonErrorAggregation rewritten_value;
    auto                 conversion_error         = j::load_file(rewritten_value, path);
    auto                 after_conversion_failure = r::file_utils::read_file(path);
    file_ok                                       = file_ok && !conversion_error && conversion_error.error().code() == r::error_code::conversion_error
                                                 && conversion_error.error().message().find("first") != std::string::npos
                                                 && conversion_error.error().message().find("items") != std::string::npos && before_conversion_failure && after_conversion_failure
                                                 && *before_conversion_failure && *after_conversion_failure && **before_conversion_failure == **after_conversion_failure;
    file_ok                                       = file_ok && j::save_file(JsonFormatted{}, path, formatter).has_value();
    JsonFormatted file_formatted;
    file_formatted.nested.clear();
    file_ok = file_ok && j::load_file(file_formatted, path, formatter).has_value() && file_formatted.nested.size() == 1
           && file_formatted.nested.front().item_count == 3;
    std::filesystem::remove(path, ec);
    if (ec || !file_ok) return 62;
    auto flags      = j::serialize(static_cast<JsonPermission>(3));
    auto flags_read = j::parse<JsonPermission>(R"("READ|write")");
    if (!flags || *flags != "3" || !flags_read || std::to_underlying(*flags_read) != 3) {
        std::cerr << "flags failed\n";
        return 34;
    }
    if (j::parse<JsonByte>("256") || j::parse<JsonByte>("-1")) {
        std::cerr << "enum range failed\n";
        return 35;
    }
    if (j::parse<std::tuple<int, int>>("[1]") || j::parse<std::tuple<int, int>>("[1,2,3]")) {
        std::cerr << "tuple size failed\n";
        return 36;
    }
    if (!j::parse<std::tuple<>>("[]") || j::parse<std::tuple<>>("[1]")) return 39;
    std::vector<JsonChild> large(20000, JsonChild{27});
    auto                   large_text = j::serialize(large);
    if (!large_text) return 37;
    auto large_result = j::parse<decltype(large)>(*large_text);
    if (!large_result || large_result->size() != large.size() || *large_result->back().id != 27) return 38;
    if (!j::deserialize(large, R"([{"child-id":3}])") || large.size() != 1 || *large.front().id != 3 || !j::deserialize(large, "[]")
        || !large.empty())
        return 41;
    if (j::parse<bool>("true false") || j::parse<std::optional<int>>("null false") || j::parse<int>("12 34")
        || j::parse<std::string>(R"("valid" "extra")"))
        return 48;
    if (j::parse<int>("2147483648") || j::parse<unsigned>("-1") || j::parse<float>("1e100")) return 49;
    return 0;
}
