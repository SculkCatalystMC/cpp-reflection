// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include "sculk/reflection/jsonc/options.hpp"
#include "sculk/reflection/jsonc/reflection.hpp"
#include "tests.hpp"
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <new>
#include <set>
#include <variant>
#include <vector>

namespace r = sculk::reflection;
namespace j = sculk::reflection::jsonc;

struct NumberText {
    std::string value;
};
struct ThrowingValue {
    // NOLINTNEXTLINE(google-explicit-constructor)
    operator std::string() const { throw std::bad_alloc(); }
};
struct ThrowingNumber {};
namespace sculk::reflection::jsonc {
template <>
struct serializer<NumberText> {
    static std::string               to_any_number(const NumberText& n) { return n.value; }
    static std::optional<NumberText> from_any_number(std::string_view n) { return NumberText{std::string(n)}; }
};
template <>
struct serializer<ThrowingNumber> {
    static double                        to_float(const ThrowingNumber&) { throw std::bad_alloc(); }
    static std::optional<ThrowingNumber> from_float(double) { return ThrowingNumber{}; }
};
} // namespace sculk::reflection::jsonc

enum class Choice { first, second };
enum Unscoped { unscoped_zero, unscoped_one };
enum UnscopedNegative { negative_low = -4, negative_high = 3 };
enum UnscopedZero { zero_only = 0 };
enum UnscopedFlags { unscoped_read = 1, unscoped_write = 2 };
enum class Bounds { below = -129, low = -128, high = 127, above = 128 };
enum class CharEnum : char { letter = 65 };
enum class BoolEnum : bool { no = false, yes = true };
enum class Extended { named = 1000, value = 1001 };
enum class Wide : std::uint64_t { big = 1ULL << 63 };
enum class Flags : std::uint64_t { none = 0, read = 1, write = 2, high = 1ULL << 63 };
enum class SignedFlags : int { low = 1, high = std::numeric_limits<int>::min() };
enum class TinyFlags : unsigned char { low = 1, high = 128 };
enum class Named { large = 5000, other = -9000 };
enum class Overlay { first = 0, second = 1, third = 2, outside = 1000 };
enum class PartialFlags : unsigned { read = 1, write = 2, execute = 4, both = 3 };

template <>
struct sculk::reflection::enum_traits<UnscopedFlags> : sculk::reflection::enum_defaults {
    static constexpr bool is_flags = true;
};
template <>
struct sculk::reflection::enum_traits<Extended> : sculk::reflection::enum_defaults {
    static constexpr int  min     = 1000;
    static constexpr int  max     = 1002;
    static constexpr auto entries = std::array{
        std::pair{Extended::named, std::string_view{"custom_name"}}
    };
};
template <>
struct sculk::reflection::enum_traits<Wide> : sculk::reflection::enum_defaults {
    static constexpr auto entries = std::array{
        std::pair{Wide::big, std::string_view{"big"}}
    };
};
template <>
struct sculk::reflection::enum_traits<Flags> : sculk::reflection::enum_defaults {
    static constexpr bool is_flags = true;
};
template <>
struct sculk::reflection::enum_traits<SignedFlags> : sculk::reflection::enum_defaults {
    static constexpr bool is_flags = true;
};
template <>
struct sculk::reflection::enum_traits<TinyFlags> : sculk::reflection::enum_defaults {
    static constexpr bool is_flags = true;
};
template <>
struct sculk::reflection::enum_traits<Named> : sculk::reflection::enum_defaults {
    static constexpr auto entries = std::array{
        std::pair{Named::large, std::string_view{"large"}},
        std::pair{Named::other, std::string_view{"other"}}
    };
};
template <>
struct sculk::reflection::enum_traits<Overlay> : sculk::reflection::enum_defaults {
    static constexpr auto entries = std::array{
        std::pair{Overlay::first,   std::string_view{"custom"}},
        std::pair{Overlay::outside, std::string_view{"SECOND"}}
    };
};
template <>
struct sculk::reflection::enum_traits<PartialFlags> : sculk::reflection::enum_defaults {
    static constexpr bool is_flags = true;
    static constexpr auto entries  = std::array{
        std::pair{PartialFlags::read, std::string_view{"r"}   },
        std::pair{PartialFlags::both, std::string_view{"both"}}
    };
};
struct Settings {
    r::annotated<int, "comment">            count{5};
    r::renamed<std::string, "display-name"> name{"example"};
    std::vector<int>                        values{1, 2, 3};
    std::list<int>                          list{4, 5};
    std::set<int>                           set{6, 7};
    std::map<int, std::string>              labels{
        {12, "twelve"}
    };
    std::optional<int>                                    optional{7};
    std::variant<bool, int, double>                       variant{2.5};
    std::array<int, 2>                                    pair{4, 9};
    Choice                                                choice{Choice::second};
    NumberText                                            number{"123456789012345678901234567890"};
    std::vector<sculk::jsonc::ordered_jsonc::object_type> json_objects;
};

struct Listener {
    int  calls{};
    void call(int) { ++calls; }
};
struct Two {
    int first{};
    int second{};
};
struct JsoncErrorAggregation {
    int                                              first{11};
    int                                              second{22};
    int                                              third{33};
    std::variant<std::monostate, int>                choice{7};
    std::variant<std::optional<int>, std::monostate> nullable{4};
};
struct JsoncNestedErrors {
    Two                  nested{1, 2};
    std::tuple<int, int> pair{3, 4};
    int                  last{5};
};
struct JsoncEscapedPath {
    r::renamed<std::vector<int>, "a/b~c"> values;
};
struct JsoncWrapperErrors {
    r::annotated<int, "original"> annotated{4};
    r::dispatcher<int, Listener>  dispatched{5};
    int                           last{6};
};
struct JsoncSortNested {
    int zz{2};
    int aa{1};
};
struct JsoncSortConfig {
    int             z{2};
    JsoncSortNested nested{};
    int             a{1};
};
struct PatchInner {
    int x{1};
    int y{2};
};
struct PatchSettings {
    PatchInner         nested{};
    std::vector<int>   values{1, 2};
    std::optional<int> optional{7};
};
struct NestedService {
    r::renamed<std::string, "host-name">       host{"localhost"};
    r::annotated<int, "service priority">      priority{3};
    r::ranged<int, 1, 100>                     limit{12};
    r::dispatcher<int, Listener>               trigger{5};
    std::vector<std::map<std::string, double>> weights;
};
struct NestedConfig {
    NestedService                        primary;
    std::vector<NestedService>           replicas;
    std::map<std::string, NestedService> by_name;
    std::optional<NestedService>         optional;
    std::variant<int, std::string>       mode{std::string{"safe"}};
    std::array<std::optional<int>, 3>    thresholds{1, std::nullopt, 5};
    Choice                               choice{Choice::second};
    NumberText                           number{"123456789012345678901234567890"};
};
struct EmptyAggregate {};
struct JsoncPolicies {
    int                                                  number{42};
    std::optional<int>                                   optional{7};
    r::annotated<std::optional<int>, "optional comment"> annotated_optional{std::optional<int>{9}};
};
struct JsoncOnlyOptional {
    r::annotated<std::optional<int>, "optional comment"> value{std::optional<int>{9}};
};
struct JsoncCommentedArray {
    r::annotated<std::vector<int>, "ports"> ports{
        {80, 443}
    };
};
struct JsoncCommentedInner {
    r::annotated<int, "default"> value{1};
};
struct JsoncCommentedObjects {
    std::vector<JsoncCommentedInner> items;
};
struct NonDefaultField {
    explicit NonDefaultField(int value) : value(value) {}
    int value;
};
struct RequiredFields {
    NonDefaultField first;
    int             second;
};
#define REFLECTION_TEST_TEN_FIELDS(N)                                                                                                                \
    int f##N##0 {}, f##N##1 {}, f##N##2 {}, f##N##3 {}, f##N##4 {}, f##N##5 {}, f##N##6 {}, f##N##7 {}, f##N##8 {}, f##N##9 {};
struct HundredFields {
    REFLECTION_TEST_TEN_FIELDS(0)
    REFLECTION_TEST_TEN_FIELDS(1)
    REFLECTION_TEST_TEN_FIELDS(2)
    REFLECTION_TEST_TEN_FIELDS(3)
    REFLECTION_TEST_TEN_FIELDS(4)
    REFLECTION_TEST_TEN_FIELDS(5)
    REFLECTION_TEST_TEN_FIELDS(6)
    REFLECTION_TEST_TEN_FIELDS(7)
    REFLECTION_TEST_TEN_FIELDS(8)
    REFLECTION_TEST_TEN_FIELDS(9)
};
#undef REFLECTION_TEST_TEN_FIELDS

static_assert(!noexcept(std::declval<r::fixed_string<4>>().operator std::string()));
static_assert(noexcept(std::declval<r::fixed_string<4>>().view()));
static_assert(!noexcept(std::declval<r::annotated<ThrowingValue>>().operator std::string()));
static_assert(!noexcept(std::declval<r::renamed<ThrowingValue, "x">>().operator std::string()));
static_assert((r::fixed_string{"ab"} + r::fixed_string{"cd"}).view() == "abcd");
static_assert(std::is_convertible_v<int, r::annotated<int>>);
static_assert(std::is_convertible_v<int, r::ranged<int>>);
static_assert(std::is_convertible_v<r::annotated<int>, int>);
static_assert(r::string_utils::str_to_enum<Choice>("SECOND") == Choice::second);
static_assert(std::same_as<j::detail::basic_jsonc<true, true>, sculk::jsonc::ordered_hash_jsonc>);
static_assert(std::same_as<j::detail::basic_jsonc<false, false>, sculk::jsonc::sorted_flat_json>);

namespace {
int failures = 0;
#define CHECK(expr)                                                                                                                                  \
    do {                                                                                                                                             \
        if (!(expr)) {                                                                                                                               \
            std::cerr << __FILE__ << ':' << __LINE__ << ": " << #expr << '\n';                                                                       \
            ++failures;                                                                                                                              \
        }                                                                                                                                            \
    } while (false)

template <bool O, bool A>
void round_trip() {
    Settings input;
    input.json_objects.emplace_back();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access) -- object subscript inserts a key.
    input.json_objects.back()["value"] = 13;
    auto encoded                       = j::serialize_document<O, A>(input);
    CHECK(encoded.has_value());
    if (!encoded) { return; }
    auto text = encoded->dump();
    CHECK(text.has_value());
    if (!text) { return; }
    using J     = j::detail::basic_jsonc<!O, A>;
    auto parsed = J::parse_full(*text);
    CHECK(parsed.has_value());
    if (!parsed) { return; }
    Settings result;
    result.values.clear();
    result.labels.clear();
    auto decoded = j::deserialize_document<O, A>(result, *parsed);
    CHECK(decoded.has_value());
    if (!decoded) {
        std::cerr << decoded.error().message() << '\n';
        return;
    }
    Settings inferred;
    CHECK(j::deserialize_document(inferred, *parsed));
    CHECK(*result.count == 5);
    CHECK(*result.name == "example");
    CHECK(result.values == input.values);
    CHECK(result.list == input.list);
    CHECK(result.set == input.set);
    CHECK(result.labels == input.labels);
    CHECK(result.optional == input.optional);
    CHECK(result.variant == input.variant);
    CHECK(result.pair == input.pair);
    CHECK(result.choice == input.choice);
    CHECK(result.number.value == input.number.value);
    CHECK(result.json_objects.size() == 1);
    if (result.json_objects.size() == 1) {
        const auto& object = result.json_objects.front();
        // JSONC object access returns an expected and is checked below.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        auto value = object["value"];
        CHECK(value.has_value());
        if (value) {
            auto number = value->get().get<int>();
            CHECK(number && *number == 13);
        }
    }
    if constexpr (A) { CHECK(result.count.has_comments()); }
}

void text_conversion() {
    Settings input;
    auto     encoded = j::serialize(input);
    CHECK(encoded);
    if (!encoded) return;
    CHECK(encoded->find("\"count\"") != std::string::npos);
    auto parsed = j::parse<Settings>(*encoded);
    CHECK(parsed && *parsed->count == *input.count && parsed->values == input.values);

    std::string output = "previous value";
    CHECK(j::serialize(input, output));
    CHECK(output == *encoded);

    const std::string invalid_utf8(1, static_cast<char>(0xff));
    CHECK(!j::serialize(invalid_utf8, output));
    CHECK(output == *encoded);

    auto document = j::serialize_document(input);
    CHECK(document);
    if (document) {
        Settings from_document;
        CHECK(j::deserialize_document(from_document, *document));
        CHECK(*from_document.count == *input.count);
    }

    Settings from_text;
    CHECK(j::deserialize(from_text, "// settings\n{\"count\": 9}"));
    CHECK(*from_text.count == 9);
}

template <bool O, bool A>
void nested_round_trip() {
    using J = j::detail::basic_jsonc<!O, A>;
    NestedConfig input;
    *input.primary.host     = "primary";
    *input.primary.priority = 7;
    *input.primary.limit    = 42;
    input.primary.weights   = {
        {{"blue", 1.5}, {"green", 2.25}},
        {{"red", 0.5}}
    };
    input.replicas.push_back(input.primary);
    *input.replicas.front().host = "replica";
    input.by_name.emplace("main", input.primary);
    input.optional = input.primary;
    j::serialization_options opts;
    opts.keep_null = true;
    auto encoded   = j::serialize_document<O, A>(input, opts);
    CHECK(encoded);
    if (!encoded) { return; }
    auto text = encoded->dump();
    CHECK(text);
    if (!text) { return; }
    auto parsed = J::parse_full(*text);
    CHECK(parsed);
    if (!parsed) { return; }

    auto expected = J::parse_full(R"({
        "primary":{"host-name":"primary","priority":7,"limit":42,"trigger":5,"weights":[{"blue":1.5,"green":2.25},{"red":0.5}]},
        "replicas":[{"host-name":"replica","priority":7,"limit":42,"trigger":5,"weights":[{"blue":1.5,"green":2.25},{"red":0.5}]}],
        "by_name":{"main":{"host-name":"primary","priority":7,"limit":42,"trigger":5,"weights":[{"blue":1.5,"green":2.25},{"red":0.5}]}},
        "optional":{"host-name":"primary","priority":7,"limit":42,"trigger":5,"weights":[{"blue":1.5,"green":2.25},{"red":0.5}]},
        "mode":"safe","thresholds":[1,null,5],"choice":"second","number":123456789012345678901234567890
    })");
    CHECK(expected && *parsed == *expected);

    NestedConfig result;
    auto         decoded = j::deserialize_document<O, A>(result, *parsed);
    CHECK(decoded);
    if (!decoded) {
        std::cerr << decoded.error().message() << '\n';
        return;
    }
    CHECK(*result.primary.host == "primary");
    CHECK(*result.primary.priority == 7);
    CHECK(*result.primary.limit == 42);
    CHECK(*result.primary.trigger == 5 && result.primary.trigger.listener().calls == 1);
    CHECK(result.primary.weights == input.primary.weights);
    CHECK(result.replicas.size() == 1 && *result.replicas.front().host == "replica");
    auto main_service = result.by_name.find("main");
    CHECK(result.by_name.size() == 1 && main_service != result.by_name.end() && main_service->second.weights == input.primary.weights);
    CHECK(result.optional && *result.optional->host == "primary");
    CHECK(result.mode == input.mode);
    CHECK(result.thresholds == input.thresholds);
    CHECK(result.choice == input.choice);
    CHECK(result.number.value == input.number.value);
    if constexpr (A) {
        CHECK(result.primary.priority.get_comments() == input.primary.priority.get_comments());
        CHECK(result.replicas.size() == 1 && result.replicas.front().priority.get_comments() == input.primary.priority.get_comments());
    }

    auto invalid = J::parse_full(R"({"replicas":[{"host-name":"ok","priority":1,"limit":2,"weights":[]},{"host-name":"bad","priority":"oops"}]})");
    CHECK(invalid);
    if (invalid) {
        NestedConfig target;
        target.replicas.push_back(input.primary);
        auto failure = j::deserialize_document<O, A>(target, *invalid);
        CHECK(!failure);
        if (!failure) {
            CHECK(failure.error().details().size() == 1);
            if (failure.error().details().size() == 1) {
                CHECK(failure.error().details().front().code == r::error_code::type_mismatch);
                CHECK(failure.error().details().front().path == "/replicas/1/priority");
            }
        }
        CHECK(target.replicas.size() == 1 && *target.replicas.front().host == "primary");
    }
}

void sort_key_options() {
    JsoncSortConfig input;
    auto            defaults                = j::serialize_document(input);
    auto            unsorted                = j::serialize_document<false>(input);
    auto            sorted                  = j::serialize_document<true>(input);
    auto            sorted_without_comments = j::serialize_document<true, false>(input);
    CHECK(defaults && unsorted && sorted && sorted_without_comments);
    if (!defaults || !unsorted || !sorted || !sorted_without_comments) { return; }
    auto default_text     = defaults->dump(-1);
    auto unsorted_text    = unsorted->dump(-1);
    auto sorted_text      = sorted->dump(-1);
    auto no_comments_text = sorted_without_comments->dump(-1);
    CHECK(default_text && *default_text == R"({"z":2,"nested":{"zz":2,"aa":1},"a":1})");
    CHECK(unsorted_text && default_text && *unsorted_text == *default_text);
    CHECK(sorted_text && *sorted_text == R"({"a":1,"nested":{"aa":1,"zz":2},"z":2})");
    CHECK(no_comments_text && sorted_text && *no_comments_text == *sorted_text);

    JsoncSortConfig inferred;
    JsoncSortConfig explicit_order;
    auto            formatter = [](std::string_view name) { return name; };
    CHECK(j::deserialize_document(inferred, *sorted));
    CHECK(j::deserialize_document(inferred, *sorted, formatter));
    CHECK(j::deserialize_document<true>(explicit_order, *sorted));
    CHECK(j::deserialize_document<true>(explicit_order, *sorted, formatter));
    CHECK(j::deserialize_document<false>(explicit_order, *unsorted));
    CHECK((j::deserialize_document<true, false>(explicit_order, *sorted_without_comments)));
    CHECK(j::deserialize_document<true>(explicit_order, *sorted_without_comments));
    CHECK(j::deserialize_document(inferred, *sorted_without_comments));
    auto formatted = j::serialize_document<true>(input, formatter);
    CHECK(formatted);
    if (formatted) {
        auto formatted_text = formatted->dump(-1);
        CHECK(formatted_text && sorted_text && *formatted_text == *sorted_text);
    }

    const std::filesystem::path path = "reflection-test-sort.jsonc";
    CHECK(!std::filesystem::exists(path));
    if (std::filesystem::exists(path)) { return; }
    j::serialization_options opts;
    opts.indent = -1;
    CHECK((j::save_file<true, false>(input, path, opts)));
    auto file = r::file_utils::read_file(path);
    CHECK(file && *file && sorted_text && **file == *sorted_text);
    JsoncSortConfig loaded;
    CHECK((j::load_file<true, false>(loaded, path, j::deserialization_options{})));
    CHECK(loaded.z == input.z && loaded.nested.zz == input.nested.zz && loaded.a == input.a);
    CHECK((j::load_file<false, false>(loaded, path)));
    file = r::file_utils::read_file(path);
    CHECK(file && *file && sorted_text && **file == *sorted_text);
    std::error_code ec;
    std::filesystem::remove(path, ec);
    CHECK(!ec);
}

void nested_options() {
    using J = sculk::jsonc::ordered_jsonc;
    NestedConfig input;
    auto         defaults = j::serialize_document(input);
    CHECK(defaults);
    if (defaults) {
        auto present = defaults->contains("optional");
        CHECK(present && !*present);
    }

    auto document = J::parse_full(R"({"primary":{"host-name":"site","priority":8,"limit":1000,"trigger":12,"weights":[]}})");
    CHECK(document);
    if (document) {
        NestedConfig result;
        auto         decoded = j::deserialize_document(result, *document);
        CHECK(decoded);
        CHECK(*result.primary.limit == 100);
        CHECK(*result.primary.trigger == 12 && result.primary.trigger.listener().calls == 1);

        j::deserialization_options strict;
        strict.check_missing_fields = true;
        CHECK(!j::deserialize_document(result, *document, strict));
    }
}

void null_and_unknown_options() {
    using J      = sculk::jsonc::ordered_jsonc;
    auto missing = J::parse_full(R"({"number":null,"extra":1})");
    CHECK(missing);
    if (!missing) return;
    JsoncPolicies result;
    CHECK(j::deserialize_document(result, *missing));
    CHECK(result.number == 42 && !result.optional && !result.annotated_optional.storage());
    j::deserialization_options strict;
    strict.check_unknown_fields = true;
    CHECK(!j::deserialize_document(result, *missing, strict));
    auto empty = J::parse_full("{}");
    CHECK(empty);
    if (!empty) return;
    strict.check_unknown_fields = false;
    strict.check_missing_fields = true;
    JsoncOnlyOptional wrapped;
    CHECK(j::deserialize_document(wrapped, *empty, strict));
    CHECK(!wrapped.value.storage());
    auto omitted = j::serialize_document(result);
    CHECK(omitted);
    if (!omitted) return;
    auto present = omitted->contains("optional");
    CHECK(present && !*present);
    j::serialization_options keep;
    keep.keep_null = true;
    auto retained  = j::serialize_document(result, keep);
    CHECK(retained);
    if (retained) {
        // JSONC object access returns an expected and is checked below.
        // NOLINTNEXTLINE(cppcoreguidelines-pro-bounds-avoid-unchecked-container-access)
        auto item = (*retained)["optional"];
        CHECK(item && item->get().is_null());
    }
}

void sequence_comments() {
    const std::filesystem::path path = "reflection-test-sequence-comments.jsonc";
    CHECK(!std::filesystem::exists(path));
    if (std::filesystem::exists(path)) return;
    constexpr std::string_view trailing_comma_input = "{\n // retained\n \"ports\": [80,],\n}\n";
    CHECK(r::file_utils::write_file(path, trailing_comma_input));
    JsoncCommentedArray trailing_comma_value;
    trailing_comma_value.ports.storage().push_back(80);
    CHECK(j::save_file(trailing_comma_value, path));
    auto trailing_comma_content = r::file_utils::read_file(path);
    CHECK(trailing_comma_content && *trailing_comma_content && (**trailing_comma_content).find("retained") != std::string::npos);
    constexpr std::string_view input = "{\n \"ports\": [\n // first port\n 80,\n // second port\n 443\n ] // all ports\n}\n";
    CHECK(r::file_utils::write_file(path, input));
    JsoncCommentedArray value;
    value.ports.storage().push_back(8080);
    CHECK(j::save_file(value, path));
    auto content = r::file_utils::read_file(path);
    CHECK(
        content && *content && (**content).find("first port") != std::string::npos && (**content).find("second port") != std::string::npos
        && (**content).find("all ports") != std::string::npos
    );
    CHECK(r::file_utils::write_file(path, input));
    value.ports.storage().front() = 81;
    CHECK(j::save_file(value, path));
    content = r::file_utils::read_file(path);
    CHECK(content && *content && (**content).find("first port") == std::string::npos && (**content).find("second port") != std::string::npos);
    constexpr std::string_view object_input = "{ \"items\": [ { // item\n // value comment\n \"value\": 1 } ] }";
    CHECK(r::file_utils::write_file(path, object_input));
    JsoncCommentedObjects objects;
    CHECK(j::load_file(objects, path));
    if (!objects.items.empty()) {
        *objects.items.front().value = 2;
        CHECK(j::save_file(objects, path));
        content = r::file_utils::read_file(path);
        CHECK(content && *content && (**content).find("value comment") != std::string::npos);
    } else CHECK(false);
    std::error_code error;
    std::filesystem::remove(path, error);
    CHECK(!error);
}

template <bool O, bool A>
void merge_integration() {
    using J             = j::detail::basic_jsonc<!O, A>;
    auto encoded        = j::serialize_document<O, A>(PatchSettings{});
    auto patch          = J::parse_full(R"({"nested":{"x":null,"y":9},"values":[3],"optional":null})");
    auto expected_patch = J::parse_full(R"({"nested":{"y":9},"values":[3]})");
    CHECK(encoded && patch && expected_patch);
    if (!encoded || !patch || !expected_patch) { return; }

    auto merged = *encoded;
    merged.merge_patch(*patch);
    CHECK(merged == *expected_patch);
    PatchSettings patched;
    auto          result = j::deserialize_document<O, A>(patched, merged);
    CHECK(result.has_value());
    CHECK(patched.nested.x == 1 && patched.nested.y == 9);
    CHECK(patched.values == std::vector<int>{3});
    CHECK(!patched.optional);

    auto expected_deep = J::parse_full(R"({"nested":{"x":null,"y":9},"values":[1,2,3],"optional":null})");
    CHECK(expected_deep.has_value());
    if (!expected_deep) { return; }
    encoded->deep_merge(*patch, true);
    auto dumped = encoded->dump();
    CHECK(dumped.has_value());
    if (!dumped) { return; }
    auto normalized = J::parse_full(*dumped);
    CHECK(normalized && *normalized == *expected_deep);
}

void errors() {
    using J         = sculk::jsonc::ordered_jsonc;
    auto wide_float = r::string_utils::str_to_num<long double>("1.25");
    CHECK(wide_float && *wide_float == 1.25L);
    CHECK(!r::string_utils::str_to_num<long double>(""));
    CHECK(!r::string_utils::str_to_num<long double>("1.25x"));
    CHECK(!r::string_utils::str_to_num<long double>("1e99999"));
    auto invalid_number = j::serialize_document(NumberText{"not a number"});
    CHECK(!invalid_number);
    CHECK(!j::serialize_document(std::numeric_limits<double>::infinity()));
    r::annotated<ThrowingValue> throwing;
    bool                        propagated = false;
    try {
        (void)throwing.operator std::string();
    } catch (const std::bad_alloc&) { propagated = true; }
    CHECK(propagated);
    propagated = false;
    try {
        auto result = j::serialize_document(ThrowingNumber{});
        CHECK(!result);
    } catch (const std::bad_alloc&) { propagated = true; }
    CHECK(propagated);
    auto invalid = J::parse_full("{\"a\": 1} trailing");
    CHECK(!invalid);
    if (!invalid) { CHECK(!invalid.error().message().empty()); }
    int  number   = 11;
    auto overflow = J::parse_full("999999999999999999999999999999");
    CHECK(overflow.has_value());
    if (overflow) {
        CHECK(!j::deserialize_document(number, *overflow));
        CHECK(number == 11);
    }
    auto     negative        = J::parse_full("-1");
    unsigned unsigned_number = 9;
    if (negative) {
        CHECK(!j::deserialize_document(unsigned_number, *negative));
        CHECK(unsigned_number == 9);
    }
    auto                         wrong = J::parse_full("\"not a number\"");
    r::dispatcher<int, Listener> dispatch{4};
    if (wrong) {
        CHECK(!j::deserialize_document(dispatch, *wrong));
        CHECK(dispatch.listener().calls == 0);
    }
    auto valid = J::parse_full("12");
    if (valid) {
        CHECK(j::deserialize_document(dispatch, *valid));
        CHECK(dispatch.listener().calls == 1);
    }
    auto             array = J::parse_full("[1,\"bad\"]");
    std::vector<int> values{42};
    if (array) {
        CHECK(!j::deserialize_document(values, *array));
        CHECK(values == std::vector<int>{42});
    }
    auto     object = J::parse_full(R"({"values": [1,"bad"]})");
    Settings settings;
    if (object) {
        auto result = j::deserialize_document(settings, *object);
        CHECK(!result);
        if (!result) { CHECK(result.error().message().find("values") != std::string::npos); }
    }
    auto                       collision = J::parse_full(R"({"1":"a","01":"b"})");
    std::map<int, std::string> map{
        {7, "unchanged"}
    };
    if (collision) {
        auto collision_result = j::deserialize_document(map, *collision);
        CHECK(!collision_result);
        if (!collision_result) {
            CHECK(collision_result.error().details().size() == 1);
            if (collision_result.error().details().size() == 1) {
                CHECK(collision_result.error().details().front().code == r::error_code::duplicate_key);
                CHECK(collision_result.error().details().front().path == "/01");
            }
        }
        CHECK(map.size() == 1 && map.at(7) == "unchanged");
    }
    auto same_name = [](std::string_view) -> std::string { return "duplicate"; };
    CHECK(!j::serialize_document(settings, same_name));
    auto one_key = J::parse_full("{\"duplicate\": 1}");
    if (one_key) {
        auto two_names = [](std::string_view) -> std::string { return "duplicate"; };
        Two  two;
        CHECK(!j::deserialize_document(two, *one_key, two_names));
    }
    r::ranged<double> negative_range{-2.0};
    CHECK(*negative_range == -2.0);
    r::renamed<std::string, "alias"> renamed{"hello"};
    CHECK(std::format("{}", renamed) == "hello");
}

void aggregate_errors_and_monostate() {
    using J = sculk::jsonc::ordered_jsonc;
    JsoncErrorAggregation value;
    auto                  input = J::parse_full(R"({"first":"bad","second":100,"third":"bad","choice":null})");
    CHECK(input);
    if (!input) return;
    auto result = j::deserialize_document(value, *input);
    CHECK(!result);
    if (!result) {
        CHECK(result.error().message().find("first") != std::string::npos);
        CHECK(result.error().message().find("third") != std::string::npos);
        CHECK(result.error().code() == r::error_code::conversion_error);
        CHECK(result.error().details().size() == 2);
        if (result.error().details().size() == 2) {
            CHECK(result.error().details().front().code == r::error_code::type_mismatch);
            CHECK(result.error().details().front().path == "/first");
            CHECK(result.error().details().back().code == r::error_code::type_mismatch);
            CHECK(result.error().details().back().path == "/third");
        }
    }
    CHECK(value.first == 11 && value.second == 100 && value.third == 33);
    auto strict_input = J::parse_full(R"({"first":"bad","second":100,"third":"bad","unknown":1})");
    CHECK(strict_input);
    j::deserialization_options strict;
    strict.check_unknown_fields = true;
    if (strict_input) {
        auto strict_errors = j::deserialize_document(value, *strict_input, strict);
        CHECK(
            !strict_errors && strict_errors.error().message().find("first") != std::string::npos
            && strict_errors.error().message().find("third") != std::string::npos
            && strict_errors.error().message().find("unknown") != std::string::npos
            && !strict_errors.error().details().empty()
            && strict_errors.error().details().back().code == r::error_code::unknown_field
            && strict_errors.error().details().back().path == "/unknown"
        );
    }
    strict.check_missing_fields = true;
    auto strict_missing_input   = J::parse_full(R"({"extra":1})");
    CHECK(strict_missing_input);
    if (strict_missing_input) {
        auto strict_missing = j::deserialize_document(value, *strict_missing_input, strict);
        CHECK(!strict_missing);
        if (!strict_missing) {
            CHECK(strict_missing.error().code() == r::error_code::conversion_error);
            CHECK(strict_missing.error().details().size() == 4);
            if (strict_missing.error().details().size() == 4) {
                CHECK(strict_missing.error().details().front().code == r::error_code::missing_field);
                CHECK(strict_missing.error().details().front().path == "/first");
                CHECK(std::next(strict_missing.error().details().begin())->path == "/second");
                CHECK(std::next(strict_missing.error().details().begin(), 2)->path == "/third");
                CHECK(strict_missing.error().details().back().code == r::error_code::unknown_field);
                CHECK(strict_missing.error().details().back().path == "/extra");
            }
        }
    }
    CHECK(std::holds_alternative<std::monostate>(value.choice));
    CHECK(std::holds_alternative<std::monostate>(value.nullable));
    value.choice = 9;
    auto missing = J::parse_full("{}");
    CHECK(missing);
    if (!missing) return;
    CHECK(j::deserialize_document(value, *missing));
    CHECK(std::holds_alternative<std::monostate>(value.choice));
    auto output = j::serialize_document(value);
    CHECK(output);
    if (output) {
        auto present = output->contains("choice");
        CHECK(present && !*present);
    }
    JsoncNestedErrors nested;
    auto              bad_nested = J::parse_full(R"({"nested":{"first":"bad","second":8},"pair":[10,"bad"],"last":9})");
    CHECK(bad_nested);
    if (bad_nested) {
        auto nested_result = j::deserialize_document(nested, *bad_nested);
        CHECK(!nested_result);
        if (!nested_result) {
            CHECK(nested_result.error().message().find("nested") != std::string::npos);
            CHECK(nested_result.error().message().find("pair") != std::string::npos);
            CHECK(nested_result.error().details().size() == 2);
            if (nested_result.error().details().size() == 2) {
                CHECK(nested_result.error().details().front().path == "/nested/first");
                CHECK(nested_result.error().details().back().path == "/pair/1");
            }
        }
        JsoncWrapperErrors wrappers;
        auto               bad_wrappers = J::parse_full(R"({ /* changed */ "annotated": "bad", "dispatched": "bad", "last": 7 })");
        CHECK(bad_wrappers);
        if (bad_wrappers) {
            CHECK(!j::deserialize_document(wrappers, *bad_wrappers));
            CHECK(*wrappers.annotated == 4 && wrappers.annotated.get_comments() == std::vector<std::string>{"original"});
            CHECK(*wrappers.dispatched == 5 && wrappers.dispatched.listener().calls == 0 && wrappers.last == 7);
        }
        CHECK(nested.nested.first == 1 && nested.nested.second == 8);
        CHECK((nested.pair == std::tuple{3, 4}));
        CHECK(nested.last == 9);
    }
    JsoncEscapedPath escaped_path;
    auto             escaped_input = J::parse_full(R"({"a/b~c":[1,"bad"]})");
    CHECK(escaped_input);
    if (escaped_input) {
        auto escaped_result = j::deserialize_document(escaped_path, *escaped_input);
        CHECK(!escaped_result);
        if (!escaped_result) {
            CHECK(escaped_result.error().details().size() == 1);
            if (escaped_result.error().details().size() == 1) {
                CHECK(escaped_result.error().details().front().code == r::error_code::type_mismatch);
                CHECK(escaped_result.error().details().front().path == "/a~1b~0c/1");
            }
        }
    }
    std::variant<std::optional<int>, std::monostate> variant{12};
    auto                                             null = J::parse_full("null");
    CHECK(null && j::deserialize_document(variant, *null) && std::holds_alternative<std::monostate>(variant));
    std::variant<int, int> repeated;
    auto                   four = J::parse_full("4");
    CHECK(four && j::deserialize_document(repeated, *four) && repeated.index() == 0);
    std::map<std::string, std::variant<std::monostate, int>> entries;
    auto                                                     map_input = J::parse_full(R"({"empty":null,"number":3})");
    CHECK(map_input && j::deserialize_document(entries, *map_input));
    CHECK(entries.contains("empty") && std::holds_alternative<std::monostate>(entries.at("empty")));
    j::serialization_options keep;
    keep.keep_null  = true;
    auto map_output = j::serialize_document(entries, keep);
    CHECK(map_output && map_output->contains("empty") && *map_output->contains("empty"));

    const std::filesystem::path path = "reflection-errors-test.jsonc";
    CHECK(r::file_utils::write_file(path, R"({"first":"bad","second":100,"third":"bad"})"));
    JsoncErrorAggregation file_value;
    auto                  file_result = j::load_file(file_value, path);
    CHECK(!file_result);
    CHECK(file_value.first == 11 && file_value.second == 100 && file_value.third == 33);
    auto rewritten = r::file_utils::read_file(path);
    CHECK(rewritten && *rewritten);
    if (rewritten && *rewritten) {
        auto parsed = J::parse_full(**rewritten);
        CHECK(parsed);
        if (parsed) {
            JsoncErrorAggregation loaded;
            CHECK(!j::deserialize_document(loaded, *parsed));
            CHECK(loaded.first == 11 && loaded.second == 100 && loaded.third == 33);
        }
    }
    std::error_code ec;
    std::filesystem::remove(path, ec);
    CHECK(!ec);
}

void utility_tests() {
    CHECK(r::string_utils::to_snake_case("HTTPServerName") == "http-server-name");
    CHECK(r::string_utils::to_pascal_case("hello-world") == "HelloWorld");
    CHECK(r::string_utils::to_camel_case("hello-world") == "helloWorld");
    const std::string high_byte(1, static_cast<char>(0xff));
    CHECK(r::string_utils::to_snake_case(high_byte) == high_byte);
    CHECK(r::string_utils::to_pascal_case(high_byte) == high_byte);
    r::annotated<int, "first", "second"> value{1};
    value.remove_comment(0);
    value.remove_comment(5);
    CHECK(value.get_comments().size() == 1 && value.get_comments().front() == "second");
}

void aggregate_tests() {
    EmptyAggregate empty;
    std::size_t    count = 0;
    r::detail::aggregate::for_each_field_with_name(empty, [&](auto, auto&) { ++count; });
    CHECK(count == 0);
    auto encoded_empty = j::serialize_document(empty);
    CHECK(encoded_empty && encoded_empty->is_object());
    if (encoded_empty) { CHECK(j::deserialize_document(empty, *encoded_empty)); }

    RequiredFields required{NonDefaultField{4}, 5};
    std::string    names;
    r::detail::aggregate::for_each_field_with_name(required, [&](std::string_view name, auto&, auto) { names += name; });
    CHECK(names == "firstsecond");

    const Two constant{3, 4};
    int       sum = 0;
    r::detail::aggregate::for_each_field_with_name(constant, [&](std::string_view, const auto& field) { sum += field; });
    CHECK(sum == 7);

    HundredFields hundred;
    count = 0;
    r::detail::aggregate::for_each_field_with_name(hundred, [&](std::string_view name, int& field, std::size_t index) {
        CHECK(name == std::format("f{:02}", index));
        field = static_cast<int>(index);
        ++count;
    });
    CHECK(count == 100);
    CHECK(hundred.f00 == 0 && hundred.f99 == 99);
}

void enum_tests() {
    using namespace r::string_utils;
    CHECK(str_to_enum<Choice>("SECOND") == Choice::second);
    CHECK(!str_to_enum<Choice>("SECOND", true));
    CHECK(str_to_enum<Unscoped>("unscoped_one") == unscoped_one);
    CHECK(enum_to_str(unscoped_zero) == "unscoped_zero");
    CHECK(!str_to_enum<Unscoped>("missing"));
    CHECK(str_to_enum<UnscopedNegative>("negative_low") == negative_low);
    CHECK(enum_to_str(negative_high) == "negative_high");
    CHECK(str_to_enum<UnscopedZero>("zero_only") == zero_only);
    CHECK(str_to_enum<UnscopedFlags>("unscoped_read|unscoped_write") == static_cast<UnscopedFlags>(3));
    CHECK(enum_to_str(Bounds::low) == "low");
    CHECK(enum_to_str(Bounds::high) == "high");
    CHECK(!enum_to_str(Bounds::below));
    CHECK(!str_to_enum<Bounds>("above"));
    CHECK((str_to_enum<Bounds, true>("128") == Bounds::above));
    CHECK((enum_to_str<Bounds, true>(Bounds::below) == "-129"));
    CHECK(str_to_enum<CharEnum>("letter") == CharEnum::letter);
    CHECK(str_to_enum<BoolEnum>("yes") == BoolEnum::yes);
    CHECK((str_to_enum<BoolEnum, true>("1") == BoolEnum::yes));
    CHECK((!str_to_enum<BoolEnum, true>("2")));
    CHECK(str_to_enum<Extended>("value") == Extended::value);
    CHECK(enum_to_str(Extended::value) == "value");
    CHECK(str_to_enum<Extended>("custom_name") == Extended::named);
    CHECK(str_to_enum<Wide>("big") == Wide::big);
    CHECK(enum_to_str(Named::other) == "other");
    CHECK(str_to_enum<Named>("large") == Named::large);
    CHECK(enum_to_str(Overlay::first) == "custom");
    CHECK(str_to_enum<Overlay>("custom") == Overlay::first);
    CHECK(!str_to_enum<Overlay>("first"));
    CHECK(enum_to_str(Overlay::third) == "third");
    CHECK(str_to_enum<Overlay>("third") == Overlay::third);
    CHECK(enum_to_str(Overlay::outside) == "SECOND");
    CHECK(str_to_enum<Overlay>("second") == Overlay::outside);
    CHECK(!str_to_enum<Overlay>("second", true));
    CHECK(!enum_to_str(Overlay::second));

    CHECK(enum_to_str(PartialFlags::both) == "both");
    CHECK(str_to_enum<PartialFlags>("both") == PartialFlags::both);
    CHECK(enum_to_str(PartialFlags::write) == "write");
    CHECK(str_to_enum<PartialFlags>("write") == PartialFlags::write);
    CHECK(!str_to_enum<PartialFlags>("read"));
    auto partial = static_cast<PartialFlags>(5);
    CHECK(enum_to_str(partial) == "r|execute");
    CHECK(str_to_enum<PartialFlags>("r|execute") == partial);
    CHECK(!str_to_enum<PartialFlags>("r|"));
    auto explicit_json = j::serialize_document(PartialFlags::both);
    CHECK(explicit_json);
    if (explicit_json) {
        auto text = explicit_json->get<std::string>();
        CHECK(text && *text == "both");
        PartialFlags decoded{};
        CHECK(j::deserialize_document(decoded, *explicit_json));
        CHECK(decoded == PartialFlags::both);
    }
    auto automatic_json = j::serialize_document(Overlay::third);
    CHECK(automatic_json);
    if (automatic_json) {
        auto text = automatic_json->get<std::string>();
        CHECK(text && *text == "third");
        Overlay decoded{};
        CHECK(j::deserialize_document(decoded, *automatic_json));
        CHECK(decoded == Overlay::third);
    }

    auto combined = static_cast<Flags>(static_cast<std::uint64_t>(Flags::read) | static_cast<std::uint64_t>(Flags::high));
    CHECK(enum_to_str(combined) == "read|high");
    CHECK(str_to_enum<Flags>("READ|High") == combined);
    CHECK(!str_to_enum<Flags>("read|missing"));
    CHECK(!str_to_enum<Flags>("read|"));
    CHECK(!str_to_enum<Flags>("|read"));
    CHECK(!enum_to_str(static_cast<Flags>(4)));
    CHECK(enum_to_str(Flags::none) == "none");
    CHECK(enum_to_str(SignedFlags::high) == "high");
    CHECK(str_to_enum<SignedFlags>("high") == SignedFlags::high);
    auto tiny = static_cast<TinyFlags>(129);
    CHECK(enum_to_str(tiny) == "low|high");
    CHECK(str_to_enum<TinyFlags>("low|high") == tiny);

    auto serialized = j::serialize_document(combined);
    CHECK(serialized.has_value());
    if (serialized) {
        auto text = serialized->get<std::string>();
        CHECK(text && *text == "read|high");
        Flags decoded{};
        CHECK(j::deserialize_document(decoded, *serialized));
        CHECK(decoded == combined);
    }

    auto unknown = j::serialize_document(Bounds::above);
    CHECK(unknown.has_value());
    if (unknown) {
        CHECK(unknown->is_number_integer());
        Bounds decoded{};
        CHECK(j::deserialize_document(decoded, *unknown));
        CHECK(decoded == Bounds::above);
    }
    auto invalid_name = sculk::jsonc::ordered_jsonc::parse_full("\"above\"");
    CHECK(invalid_name.has_value());
    if (invalid_name) {
        Bounds decoded{};
        CHECK(!j::deserialize_document(decoded, *invalid_name));
    }

    std::map<Named, int> values{
        {Named::large,              1},
        {static_cast<Named>(12345), 2}
    };
    auto object = j::serialize_document(values);
    CHECK(object.has_value());
    if (object) {
        std::map<Named, int> decoded;
        CHECK(j::deserialize_document(decoded, *object));
        CHECK(decoded == values);
    }
}

void files() {
    const std::filesystem::path path = "reflection-test-config.jsonc";
    std::error_code             ec;
    std::filesystem::remove(path, ec);
    CHECK(!ec);
    Settings input;
    auto     missing = j::load_file(input, path);
    CHECK(!missing && missing.error().code() == r::error_code::file_not_found);
    CHECK(!std::filesystem::exists(path));
    auto created = j::save_file(input, path);
    CHECK(created.has_value());
    CHECK(std::filesystem::exists(path));
    *input.name = "updated";
    auto saved  = j::save_file(input, path);
    CHECK(saved.has_value());
    if (saved) {
        Settings output;
        auto     loaded = j::load_file(output, path);
        CHECK(loaded.has_value());
        CHECK(*output.name == "updated");
        CHECK(output.number.value == input.number.value);
        auto     original     = r::file_utils::read_file(path);
        Settings invalid_utf8 = input;
        *invalid_utf8.name    = std::string(1, static_cast<char>(0xff));
        j::serialization_options ascii;
        ascii.ensure_ascii = true;
        CHECK(!j::save_file(invalid_utf8, path, ascii));
        auto after = r::file_utils::read_file(path);
        CHECK(original && after && *original == *after);
    }
    CHECK(r::file_utils::write_file(path, R"({"count":5})"));
    CHECK(j::save_file(Settings{}, path));
    auto uncommented = r::file_utils::read_file(path);
    CHECK(uncommented && *uncommented && (**uncommented).find("comment") == std::string::npos);
    {
        std::ofstream file(path, std::ios::binary | std::ios::trunc);
        file << "{\"count\": 1} trailing";
    }
    auto invalid = j::load_file(input, path);
    CHECK(!invalid);
    CHECK(invalid.error().code() == r::error_code::parse_error);
    auto missing_read = j::load_file(input, path / "missing");
    CHECK(!missing_read && missing_read.error().code() == r::error_code::file_not_found);
    j::serialization_options no_comment_merge;
    no_comment_merge.keep_extra_comments = false;
    auto write_error                     = j::save_file(input, path / "child", no_comment_merge);
    CHECK(!write_error && write_error.error().code() == r::error_code::file_write_failed && !write_error.error().message().empty());
    double non_finite   = std::numeric_limits<double>::infinity();
    auto   failing_save = j::save_file(non_finite, path);
    CHECK(!failing_save && failing_save.error().code() == r::error_code::serialization_error);
    CHECK(r::file_utils::write_file(path, ""));
    auto empty_read = j::load_file(input, path);
    CHECK(!empty_read && empty_read.error().code() == r::error_code::parse_error);
    CHECK(r::file_utils::write_file(path, "{\"count\": 1} trailing"));
    if (!invalid) { CHECK(invalid.error().message().find("trailing") != std::string::npos); }
    CHECK(!j::save_file(input, path));
    auto content = r::file_utils::read_file(path);
    CHECK(content && *content && (**content).find("trailing") != std::string::npos);
    CHECK(!j::save_file(input, path / "child"));
    auto invalid_save = j::save_file(std::numeric_limits<double>::infinity(), path);
    CHECK(!invalid_save && invalid_save.error().code() == r::error_code::serialization_error);
    auto after_failed_save = r::file_utils::read_file(path);
    CHECK(after_failed_save && *after_failed_save && **after_failed_save == "{\"count\": 1} trailing");
    std::filesystem::remove(path, ec);
    CHECK(!ec);
    const std::filesystem::path directory = "reflection-test-directory";
    CHECK(std::filesystem::create_directory(directory, ec));
    CHECK(!ec);
    CHECK(!r::file_utils::write_file(directory, "content"));
    CHECK(std::filesystem::is_directory(directory));
    std::filesystem::remove(directory, ec);
    CHECK(!ec);
}
void nested_files() {
    const std::filesystem::path directory = "reflection-test-nested-dir";
    std::error_code             ec;
    bool                        created = std::filesystem::create_directory(directory, ec);
    CHECK(created && !ec);
    if (!created || ec) { return; }
    const auto   path = directory / "config.jsonc";
    NestedConfig input;
    *input.primary.host = "file-host";
    input.replicas.push_back(input.primary);
    CHECK(j::save_file(input, path));

    NestedConfig result;
    auto         loaded = j::load_file(result, path);
    CHECK(loaded);
    if (loaded) {
        CHECK(*result.primary.host == "file-host");
        CHECK(result.replicas.size() == 1 && *result.replicas.front().host == "file-host");
        CHECK(result.primary.priority.get_comments() == input.primary.priority.get_comments());
    }
    std::filesystem::remove(path, ec);
    CHECK(!ec);
    std::filesystem::remove(directory, ec);
    CHECK(!ec);
}
} // namespace

int test_jsonc() {
    null_and_unknown_options();
    text_conversion();
    sequence_comments();
    round_trip<true, true>();
    round_trip<true, false>();
    round_trip<false, true>();
    round_trip<false, false>();
    nested_round_trip<true, true>();
    nested_round_trip<true, false>();
    nested_round_trip<false, true>();
    nested_round_trip<false, false>();
    nested_options();
    sort_key_options();
    merge_integration<true, true>();
    merge_integration<true, false>();
    merge_integration<false, true>();
    merge_integration<false, false>();
    errors();
    aggregate_errors_and_monostate();
    utility_tests();
    aggregate_tests();
    enum_tests();
    files();
    nested_files();
    return failures ? 1 : 0;
}
