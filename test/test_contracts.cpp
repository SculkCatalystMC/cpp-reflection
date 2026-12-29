// Copyright © 2026 SculkCatalystMC. All rights reserved.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL was not
// distributed with this file, You can obtain one at http://mozilla.org/MPL/2.0/.
//
// SPDX-License-Identifier: MPL-2.0

#include "sculk/reflection/properties/reflection.hpp"
#ifdef REFLECTION_TEST_JSON
#include "sculk/reflection/json/reflection.hpp"
#endif
#ifdef REFLECTION_TEST_JSONC
#include "sculk/reflection/jsonc/reflection.hpp"
#endif
#ifdef REFLECTION_TEST_YAML
#include "sculk/reflection/yaml/reflection.hpp"
#endif
#ifdef REFLECTION_TEST_TOML
#include "sculk/reflection/toml/reflection.hpp"
#endif
#include "tests.hpp"

#include <algorithm>
#include <iostream>

namespace r = sculk::reflection;

struct ContractFields {
    std::int8_t first{7};
    int         last{8};
};
struct ContractCommented {
    r::annotated<int, "default comment"> first{7};
    int                                  last{8};
};
struct ContractOptional {
    std::optional<int> optional{9};
};
struct ContractInvalidString {
    std::string first = std::string(1, static_cast<char>(0xff));
};

namespace {

template <typename Options>
void set_comment_merge(Options& opts, bool merge, bool ignore = false) {
    if constexpr (requires { opts.keep_extra_comments; }) opts.keep_extra_comments = merge;
    if constexpr (requires { opts.ignore_comments; }) opts.ignore_comments = ignore;
    if constexpr (requires { opts.ensure_ascii; }) opts.ensure_ascii = true;
}

#define CONTRACT_FORMAT(Name, Namespace, Bad, Range, Strict, Seed, BadSyntax, Empty, BadCode)                                                        \
    struct Name {                                                                                                                                    \
        static constexpr std::string_view name = #Name;                                                                                              \
        static constexpr std::string_view bad = (Bad), range = (Range), strict = (Strict), seed = (Seed), bad_syntax = (BadSyntax), empty = (Empty); \
        static constexpr r::error_code    bad_code = r::error_code::BadCode;                                                                         \
        template <typename T>                                                                                                                        \
        static auto deserialize(T& value, std::string_view text, bool strict_fields = false) {                                                       \
            Namespace::deserialization_options opts;                                                                                                 \
            opts.check_missing_fields = strict_fields;                                                                                               \
            opts.check_unknown_fields = strict_fields;                                                                                               \
            return Namespace::deserialize(value, text, opts);                                                                                        \
        }                                                                                                                                            \
        template <typename T>                                                                                                                        \
        static auto serialize(const T& value, std::string& output) {                                                                                 \
            Namespace::serialization_options opts;                                                                                                   \
            set_comment_merge(opts, true);                                                                                                           \
            return Namespace::serialize(value, output, opts);                                                                                        \
        }                                                                                                                                            \
        template <typename T>                                                                                                                        \
        static auto load(T& value, const std::filesystem::path& path) {                                                                              \
            return Namespace::load_file(value, path);                                                                                                \
        }                                                                                                                                            \
        template <typename T>                                                                                                                        \
        static auto save(const T& value, const std::filesystem::path& path, bool merge = true, bool ignore = false) {                                \
            Namespace::serialization_options opts;                                                                                                   \
            set_comment_merge(opts, merge, ignore);                                                                                                  \
            return Namespace::save_file(value, path, opts);                                                                                          \
        }                                                                                                                                            \
    }

CONTRACT_FORMAT(
    PropertiesContract,
    r::properties,
    "first=bad\nlast=42\n",
    "first=128\nlast=42\n",
    "extra=1\n",
    "first=1\n# user comment\nlast=2\norphan=3\n",
    "first=\\uZZZZ\n",
    std::string_view{},
    invalid_value
);
#ifdef REFLECTION_TEST_JSON
CONTRACT_FORMAT(
    JsonContract,
    r::json,
    R"({"first":"bad","last":42})",
    R"({"first":128,"last":42})",
    R"({"extra":1})",
    R"({"first":1,"last":2,"orphan":3})",
    "{",
    "{}",
    type_mismatch
);
#endif
#ifdef REFLECTION_TEST_JSONC
CONTRACT_FORMAT(
    JsoncContract,
    r::jsonc,
    R"({"first":"bad","last":42})",
    R"({"first":128,"last":42})",
    R"({"extra":1})",
    "{ \"first\":1,\n// user comment\n\"last\":2,\"orphan\":3}",
    "{",
    "{}",
    type_mismatch
);
#endif
#ifdef REFLECTION_TEST_YAML
CONTRACT_FORMAT(
    YamlContract,
    r::yaml,
    "first: bad\nlast: 42\n",
    "first: 128\nlast: 42\n",
    "extra: 1\n",
    "first: 1\n# user comment\nlast: 2\norphan: 3\n",
    "first: [",
    "{}",
    invalid_value
);
#endif
#ifdef REFLECTION_TEST_TOML
CONTRACT_FORMAT(
    TomlContract,
    r::toml,
    "first = \"bad\"\nlast = 42\n",
    "first = 128\nlast = 42\n",
    "extra = 1\n",
    "first = 1\n# user comment\nlast = 2\norphan = 3\n",
    "first = [",
    std::string_view{},
    type_mismatch
);
#endif
#undef CONTRACT_FORMAT

bool has_detail(const r::error_info& error, r::error_code code, std::string_view path) {
    return std::ranges::any_of(error.details(), [&](const auto& detail) {
        return detail.code == code && detail.path == path && !detail.message.empty();
    });
}

template <typename Format>
bool check_contract() {
    auto check = [](bool condition, std::string_view step) {
        if (!condition) std::cerr << Format::name << ": " << step << '\n';
        return condition;
    };
    ContractFields value;
    auto           invalid = Format::deserialize(value, Format::bad);
    if (!check(
            !invalid && invalid.error().code() == Format::bad_code && has_detail(invalid.error(), Format::bad_code, "/first") && value.first == 7
                && value.last == 42,
            "failed field and successful sibling"
        ))
        return false;
    auto range = Format::deserialize(value, Format::range);
    if (!check(
            !range && range.error().code() == r::error_code::value_out_of_range
                && has_detail(range.error(), r::error_code::value_out_of_range, "/first") && value.first == 7,
            "numeric range code"
        ))
        return false;
    auto strict = Format::deserialize(value, Format::strict, true);
    if (!check(
            !strict && strict.error().code() == r::error_code::conversion_error && strict.error().details().size() == 3
                && has_detail(strict.error(), r::error_code::missing_field, "/first")
                && has_detail(strict.error(), r::error_code::missing_field, "/last")
                && has_detail(strict.error(), r::error_code::unknown_field, "/extra"),
            "mixed error aggregation"
        )) {
        if (!strict)
            for (const auto& issue : strict.error().details())
                std::cerr << std::to_underlying(issue.code) << ' ' << issue.path << ": " << issue.message << '\n';
        return false;
    }
    ContractOptional optional;
    if (!check(Format::deserialize(optional, Format::empty).has_value() && !optional.optional, "missing optional")) return false;
    std::string output        = "sentinel";
    auto        failed_output = Format::serialize(ContractInvalidString{}, output);
    if (!check(!failed_output && output == "sentinel", "failed output buffer remains unchanged")) return false;

    const std::filesystem::path path = std::string("reflection-contract-") + std::string(Format::name);
    if (!check(!std::filesystem::exists(path), "fixture path must not already exist")) return false;
    bool ok = [&] {
        auto missing = Format::load(value, path);
        if (!check(
                !missing && missing.error().code() == r::error_code::file_not_found && !std::filesystem::exists(path),
                "missing file is read-only"
            ))
            return false;
        if (!check(r::file_utils::write_file(path, Format::bad).has_value(), "write failing input")) return false;
        auto loaded     = Format::load(value, path);
        auto after_load = r::file_utils::read_file(path);
        if (!check(
                !loaded && has_detail(loaded.error(), Format::bad_code, "/first") && after_load && *after_load && **after_load == Format::bad,
                "failed load is read-only and preserves details"
            ))
            return false;
        if (!check(r::file_utils::write_file(path, Format::seed).has_value(), "write comment fixture")) return false;
        if (!check(Format::save(ContractCommented{}, path).has_value(), "save matching comments")) return false;
        auto saved = r::file_utils::read_file(path);
        if (!check(
                saved && *saved && (**saved).find("orphan") == std::string::npos && (**saved).find("default comment") == std::string::npos,
                "data comes from object; deleted comments stay deleted"
            ))
            return false;
        if (Format::seed.find("user comment") != std::string_view::npos
            && !check((**saved).find("user comment") != std::string::npos, "user comments retained"))
            return false;
        ContractCommented roundtrip;
        *roundtrip.first           = 99;
        auto successful_load       = Format::load(roundtrip, path);
        auto after_successful_load = r::file_utils::read_file(path);
        if (!check(
                successful_load && *roundtrip.first == 7 && roundtrip.last == 8 && after_successful_load && *after_successful_load
                    && **after_successful_load == **saved,
                "successful load is read-only"
            ))
            return false;
        auto failed_save       = Format::save(ContractInvalidString{}, path);
        auto after_failed_save = r::file_utils::read_file(path);
        if (!check(!failed_save && after_failed_save && *after_failed_save && **after_failed_save == **saved, "failed save does not replace data"))
            return false;
        if (!check(r::file_utils::write_file(path, Format::bad_syntax).has_value(), "write malformed fixture")) return false;
        if constexpr (Format::seed.find("user comment") != std::string_view::npos) {
            auto invalid_existing   = Format::save(ContractCommented{}, path);
            auto preserved_existing = r::file_utils::read_file(path);
            if (!check(
                    !invalid_existing && invalid_existing.error().code() == r::error_code::parse_error && preserved_existing && *preserved_existing
                        && **preserved_existing == Format::bad_syntax,
                    "failed old-file parsing preserves file"
                ))
                return false;
        }
        if (!check(Format::save(ContractCommented{}, path, false).has_value(), "disabled comment merge skips old parsing")) return false;
        if (!check(r::file_utils::write_file(path, Format::bad_syntax).has_value(), "write ignored-comment fixture")) return false;
        if (!check(Format::save(ContractCommented{}, path, true, true).has_value(), "ignored comments skip old parsing")) return false;
        auto ignored_comments = r::file_utils::read_file(path);
        if (!check(ignored_comments && *ignored_comments && (**ignored_comments).find("comment") == std::string::npos, "all comments omitted"))
            return false;
        return true;
    }();
    std::error_code ec;
    std::filesystem::remove(path, ec);
    return check(!ec, "fixture cleanup") && ok;
}

} // namespace

int test_contracts() {
    if (!check_contract<PropertiesContract>()) return 1;
#ifdef REFLECTION_TEST_JSON
    if (!check_contract<JsonContract>()) return 2;
#endif
#ifdef REFLECTION_TEST_JSONC
    if (!check_contract<JsoncContract>()) return 3;
#endif
#ifdef REFLECTION_TEST_YAML
    if (!check_contract<YamlContract>()) return 4;
#endif
#ifdef REFLECTION_TEST_TOML
    if (!check_contract<TomlContract>()) return 5;
#endif
    return 0;
}
