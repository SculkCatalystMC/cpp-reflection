# Reflection

[中文文档](README.zh.md)

Reflection is a **header-only C++23 reflection library** for mapping between C++
structures and structured data or files. Its reflection core and format adapters
are header-only; individual formats may use external backends that must be
compiled and linked.

Define ordinary C++ aggregate types and use the enabled format adapters to read
or write data. Formats are independent and optional, so more adapters and
backends can be added without making them dependencies of the core.

## Supported formats

| Format                     | Backend                                                       | Backend type   | CMake option              | CMake target             |
| -------------------------- | ------------------------------------------------------------- | -------------- | ------------------------- | ------------------------ |
| JSON                       | [simdjson](https://github.com/simdjson/simdjson) 5.4.1        | Static library | `REFLECTION_ENABLE_JSON`  | `reflection::json`       |
| JSON with Comments (JSONC) | [libjsonc](https://github.com/SculkCatalystMC/libjsonc) 2.1.0 | Header-only    | `REFLECTION_ENABLE_JSONC` | `reflection::jsonc`      |
| YAML                       | [libfyaml](https://github.com/pantoniou/libfyaml) 1.0.0-rc2   | Static library | `REFLECTION_ENABLE_YAML`  | `reflection::yaml`       |
| TOML                       | [toml11](https://github.com/ToruNiina/toml11) 4.4.0           | Static library | `REFLECTION_ENABLE_TOML`  | `reflection::toml`       |
| Properties                 | Built-in                                                      | Header-only    | Always available          | `reflection::reflection` |

**Backend types** describe how each format implementation is supplied:

- **Header-only:** the backend is included as headers; no backend library needs
  to be compiled or linked.
- **Static library:** the backend is compiled and linked statically. Enabling
  JSON, YAML or TOML requires building its backend, but not a separate backend
  shared library at runtime.
- **Built-in:** Properties is implemented within this library without an external
  backend dependency.

External format options default to `OFF`. The `reflection::reflection` core target
does not depend on any external backend. Only formats listed above are currently
implemented; future formats can be added to the table as they become available.

## Requirements and integration

- C++23 and a supported MSVC, Clang, or GCC compiler.
- CMake 3.20 or newer for the project; enabled backends may have additional
  build requirements.
- A C compiler when YAML is enabled, for libfyaml.

Enable the formats you need before adding the project:

```cmake
include(FetchContent)

set(REFLECTION_ENABLE_JSON ON CACHE BOOL "")
set(REFLECTION_ENABLE_JSONC ON CACHE BOOL "")
set(REFLECTION_ENABLE_YAML ON CACHE BOOL "")
set(REFLECTION_ENABLE_TOML ON CACHE BOOL "")

FetchContent_Declare(
    reflection
    GIT_REPOSITORY https://github.com/SculkCatalystMC/cpp-reflection.git
    GIT_TAG main # Pin a commit or release for reproducible builds.
)
FetchContent_MakeAvailable(reflection)

add_executable(app main.cpp)
target_link_libraries(app PRIVATE
    reflection::json
    reflection::jsonc
    reflection::yaml
    reflection::toml
)
```

Omit unused options and targets. Use `reflection::reflection` alone for the
header-only core. CMake fetches the enabled backends and builds the compiled
ones as static libraries.

To install a configured build, run `cmake --install build --prefix <prefix>`.
Consumers can use `find_package(reflection CONFIG REQUIRED)` and link the core
or any format target enabled when the package was built.
The installation always includes the shared core and Properties headers, and includes external format
adapter headers only for formats enabled during configuration. Install to a
fresh prefix when changing enabled formats: CMake does not remove files from
earlier installations.

## JSON

Use JSON for strict JSON data and files. Its adapter uses simdjson directly and
does not go through the JSONC document model.

```cpp
#include <sculk/reflection/json/reflection.hpp>
#include <iostream>
#include <string>

struct Item {
    sculk::reflection::renamed<int, "item-id"> id{};
    std::string name;
};

int main() {
    auto item = sculk::reflection::json::parse<Item>(
        R"({"item-id":42,"name":"example"})");
    if (!item) {
        std::cerr << item.error() << '\n';
        return 1;
    }

    auto text = sculk::reflection::json::serialize(*item);
    if (!text) {
        std::cerr << text.error() << '\n';
        return 1;
    }
    std::cout << *text << '\n';
}
```

`json::deserialize` reads into an existing value; `json::load_file` and
`json::save_file` operate on files. `serialize<true>` and `save_file<true>`
sort object keys recursively. JSON rejects comments, trailing commas, trailing
content, invalid UTF-8 and non-finite numbers. Unknown fields are ignored by
default; `deserialization_options::check_unknown_fields` rejects them. Missing
or null optional fields are reset, and variants with `std::monostate` select it;
other missing or null fields retain their current values. Null object keys are omitted by default; set
`serialization_options::keep_null` to include them.

Each format has separate `serialization_options` and `deserialization_options`.
JSON serialization defaults to numeric enum values and compact output; use
`enum_cast_prefer_string`, `indent` and `ensure_ascii` to change those choices.
JSONC, YAML and TOML prefer enum names by default. `load_file` is read-only for
all formats: a missing file or a parse/conversion failure returns an error and
never creates or rewrites the input file. `save_file` is the explicit write
operation.

The adapter supports primitives, aggregates, wrappers, optional and variant
values, tuples, pairs and compatible sequence and associative containers.
This includes `std::forward_list` and `std::valarray`. Map keys may be
converted to and from strings; a custom serializer's string conversion takes
precedence over implicit string conversions. Specialize `json::serializer<T>`
to select one representation for a custom type; defining multiple conversion
pairs is a compile-time error. JSON does not retain comments.

## JSON with Comments

JSONC is intended for comment-aware configuration files. It supports
`annotated` comments, field name formatting, custom `jsonc::serializer<T>`
specializations, and configurable parsing. A specialization
with multiple valid bidirectional conversion categories fails to compile.

```cpp
#include <sculk/reflection/jsonc/reflection.hpp>
#include <iostream>
#include <string>

struct Config {
    sculk::reflection::annotated<std::string, "Server host"> host{"localhost"};
    sculk::reflection::ranged<int, 1, 65535> port{8080};
};

int main() {
    Config config{};
    auto result = sculk::reflection::jsonc::load_file(config, "config.jsonc");
    if (!result) {
        std::cerr << result.error() << '\n';
        return 1;
    }
}
```

JSONC follows the same text API as the other formats: `jsonc::serialize`
returns JSONC text, `jsonc::deserialize` accepts text, and `jsonc::parse<T>`
parses text into a new value. Every format supports writing serialized output
into a caller-provided `std::string` while retaining `serialize(value)` returning
a new string. For direct libjsonc document-tree access, use
`serialize_document` and `deserialize_document`. `load_file` and `save_file` handle files. Loading is read-only. Saving reads a
valid existing document and merges its comment state into the serialized
document before writing; for existing fields, absence of a file comment is
preserved just like an explicit comment. If the existing document cannot be
parsed or its comments cannot be merged safely, saving fails without replacing
it. Pure JSON has no comments to merge.

## YAML

Include `<sculk/reflection/yaml/reflection.hpp>` and use `yaml::parse<T>`,
`yaml::deserialize`, `yaml::serialize`, `yaml::load_file`, or `yaml::save_file`.
The adapter supports aggregates, `renamed`, `annotated`, `ranged`, `dispatcher`,
enums, primitives, strings, optional and variant values, vectors, arrays, tuples, pairs,
and compatible sequence and associative containers, including `std::forward_list`
and `std::valarray`. YAML mapping keys use native YAML nodes, so supported scalar,
sequence, and aggregate key types can be used without stringifying them. A custom
key serializer selects its declared representation. Duplicate detection and comment
matching use YAML 1.2 Core Schema key identity: `0xB` and `11` denote the same
integer key, but `"11"` denotes a string key. Specialize `yaml::serializer<T>`
with exactly one conversion category; conflicting categories fail at compile time.

```cpp
#include <sculk/reflection/yaml/reflection.hpp>
#include <iostream>
#include <string>

struct Config {
    std::string host{"localhost"};
    int port{8080};
};

int main() {
    auto config = sculk::reflection::yaml::parse<Config>(
        "host: localhost\nport: 8080\n");
    if (!config) {
        std::cerr << config.error() << '\n';
        return 1;
    }

    auto text = sculk::reflection::yaml::serialize(*config);
    if (!text) {
        std::cerr << text.error() << '\n';
        return 1;
    }
    std::cout << *text;
}
```

When saving an existing YAML file, simple changes retain its original text.
Other changes may normalize formatting and resolve aliases. Comments are
matched to existing keys and unchanged sequence elements; changed scalar
elements do not inherit their old comments. Object elements are matched by
value or position to retain field comments where possible. If the result
cannot be verified, saving returns an error without replacing the file.

YAML input resolves aliases and merge keys and supports the standard scalar,
sequence and mapping tags when compatible with the target type. Use
`yaml::tagged<T>` to retain an explicit custom tag together with a typed value;
its `tag` is YAML tag syntax such as `!count` or `!<tag:example.org,2026:x>`.
For graphs with cyclic aliases or arbitrary YAML nodes, parse a
`yaml::document` instead. It owns the libfyaml document and exposes a borrowed
`native_handle()` for editing. Loading and saving a `yaml::document` uses its
own comments rather than merging comments from a separate existing file.
Ordinary reflected value types cannot represent cyclic aliases, and unknown
tags require `tagged<T>` or `document`. Single-document APIs reject multiple
documents; use `yaml::parse_all<T>` and `yaml::serialize_all` for streams.
Numeric input supports decimal, hexadecimal, octal and binary integers, digit
separators, signed decimal floating-point values, and `.inf` and `.nan`.

## TOML

Enable `REFLECTION_ENABLE_TOML`, link `reflection::toml`, and include
`<sculk/reflection/toml/reflection.hpp>`. The `parse`, `deserialize`, `serialize`,
`load_file`, and `save_file` interfaces accept reflected aggregates or
compatible maps at the document root. Nested aggregates, arrays, maps,
tuples, pairs, enums, `optional`, `variant`, `renamed`, `annotated`, `ranged`
and `dispatcher` are supported. toml11's `toml::local_date`,
`toml::local_time`, `toml::local_datetime` and `toml::offset_datetime` types
represent TOML dates and times.
Compatible sequence and associative containers are supported, including
`std::forward_list` and `std::valarray`. A custom key string conversion takes
precedence over implicit string conversions. Specialize `toml::serializer<T>`
with exactly one conversion category; conflicting categories fail at compile time.

```cpp
#include <sculk/reflection/toml/reflection.hpp>
#include <iostream>
#include <string>
#include <vector>

struct Server {
    std::string host{"localhost"};
    std::vector<int> ports{8080};
};

struct Config {
    Server server;
};

int main() {
    auto config = sculk::reflection::toml::parse<Config>(
        "[server]\nhost = \"example.com\"\nports = [80, 443]\n");
    if (!config) {
        std::cerr << config.error() << '\n';
        return 1;
    }

    auto text = sculk::reflection::toml::serialize(*config);
    if (!text) {
        std::cerr << text.error() << '\n';
        return 1;
    }
    std::cout << *text;
}
```

TOML has no null value: absent optional fields are reset, absent variants with
`std::monostate` select it, empty fields are omitted on output, and empty array
elements are errors. Integers must fit in signed 64 bits. Invalid reflected
fields retain their values while other fields continue to be processed; errors
are returned together. Unknown fields are ignored by default. Separate
serialization and deserialization options and custom key formatters are
available. Floating-point output uses double precision; unrepresentable
`long double` values are rejected. Time fractions longer than nine digits are
rejected instead of being silently truncated.

Saving an existing file matches comments by key and unchanged array elements;
object elements can also be matched by position. File comments override default
`annotated` comments, including when a key has no comment. If comments cannot be
preserved safely, saving fails without replacing the file. Formatting may
change. For `[[array-of-tables]]`, comments on the first table header are read
as the sequence comment when the sequence is annotated and its elements are
not annotated. Loading only reads. Saving preserves existing comments when
possible and fails without replacing a file if it cannot do so safely.

## Properties

Include `<sculk/reflection/properties/reflection.hpp>` and use `properties::parse`,
`deserialize`, `serialize`, `load_file`, or `save_file`. Link `reflection::reflection`;
no external backend is required. The root is a flat aggregate of strings, booleans,
finite numbers, enums, optional and variant values, with `renamed`, `annotated`,
`ranged` and `dispatcher` wrappers. Containers and nested objects are unsupported.
Specialize `properties::serializer<T>` with `to_string` and `from_string`
to convert a custom field to and from a single properties value.

```cpp
#include <sculk/reflection/properties/reflection.hpp>
#include <iostream>
#include <optional>
#include <string>

struct Config {
    sculk::reflection::annotated<std::string, "Server host"> host{"localhost"};
    int port{8080};
    std::optional<bool> debug{};
};

int main() {
    auto config = sculk::reflection::properties::parse<Config>(
        "# Server host\nhost=example.com\nport=8080\ndebug=\n");
    if (!config) {
        std::cerr << config.error() << '\n';
        return 1;
    }

    auto text = sculk::reflection::properties::serialize(*config);
    if (!text) {
        std::cerr << text.error() << '\n';
        return 1;
    }
    std::cout << *text;
}
```

The file is UTF-8; standard escapes, Unicode surrogate pairs, continuations,
comments and duplicate keys (last value wins) are supported. Values remain strings
until converted to the destination type. Empty optional values are written as
`key=` and read as empty optionals, so `optional<string>` cannot distinguish an
empty string from no value. Variants select `monostate` for empty input when present;
otherwise alternatives are tried in declaration order. There is no type marker,
so ambiguous alternatives may not round-trip to the original type.

Saving writes the object's keys and values; unknown keys from an existing file
are removed. With comment merging enabled, matching key comments and trailing
comments come from the file, including the absence of comments. User-deleted
comments are not replaced with defaults. New keys use the object's `annotated`
comments. File output may normalize property formatting. Loading is read-only.
If the existing file is malformed, comment merging fails without replacing it.
Set `properties::serialization_options::keep_extra_comments` to `false` to use
only the object's comments, or `ignore_comments` to omit all comments. Both
options skip reading and parsing the old file, like the other commented formats.
Lines beginning with `#` or `!` after leading whitespace are comments; those
characters within a value are literal. Comments and blank lines are associated
with the following key, or with the end of the file when no key follows.
Duplicate keys are collapsed on rewrite, retaining their preceding comments.
Failed field conversions do not overwrite existing field comments.

## Reflection and errors

All three formats support `std::variant` with default-constructible alternatives.
They prefer an alternative matching the input's scalar type before trying the
remaining alternatives in declaration order. YAML also respects quoted strings
and explicit tags. No type discriminator is written, so ambiguous alternatives
may not round-trip to the original index. A `std::monostate` alternative takes
precedence for null and missing fields; null object entries are omitted unless
`keep_null` is enabled.

On field conversion errors, reflected objects collect diagnostics and continue
with other fields. Failed scalar and container fields retain their original
values; successful fields, including fields inside nested objects, are updated.
Malformed input can stop parsing. JSON and YAML copy existing optional and
sequence/tuple values to preserve them on failure; these values must therefore
be copy-constructible and move-assignable. JSONC has the same requirement for
tuple values.

All five formats provide text-based `serialize`, `deserialize`, `parse<T>`,
`load_file`, and `save_file`, including a `serialize(value, output_string)`
overload. JSONC additionally exposes explicit document-tree operations.
YAML also provides `parse_all` and `serialize_all` for document streams, and
`serialize_all` supports a caller-provided string buffer. With
no options, `load_file(value, path)` is read-only in every format and returns
an error for a missing file. Only `save_file` writes or creates a file.

All five formats accept a custom field-name formatter in their conversion and
file APIs. It receives a `std::string_view` and returns a string; it is applied
recursively to reflected fields, not map keys. A `renamed` field uses its
explicit name. JSON and YAML report an error if formatted field names collide.
For example:

```cpp
auto format = [](std::string_view key) { return "cfg_" + std::string(key); };
auto text = sculk::reflection::json::serialize(config, format);
auto result = sculk::reflection::json::load_file(config, "config.json", format,
    sculk::reflection::json::deserialization_options{});
auto saved = sculk::reflection::json::save_file(config, "config.json", format,
    sculk::reflection::json::serialization_options{});
```

File operations return `result_t<void>`; inspect the result and use
`error_info::code()` and `error_info::message()` to handle failures. To inspect
the original input after a failed load, read the file separately.

Ordinary aggregate fields require no registration. Reflection supports up to
100 fields on simple aggregates without base classes, C arrays, reference
fields, bit-fields or unions. Portable field-name extraction requires types
with external linkage; local and anonymous-namespace types are not portable.

Enum names are detected using compiler signatures and can be customized with
`sculk::reflection::enum_traits`. Wrapper and container support differs by
format; see the sections above.

Public conversion and file operations return `sculk::reflection::result_t<T>`,
an alias for `std::expected<T, sculk::reflection::error_info>`. Branch on
`error_info::code()` using the stable cross-format `error_code` values and use
`error_info::message()` for human-readable diagnostics. For operations without
a success value, `result_t<>` is equivalent to `result_t<void>`. Check the
result before using it. `error_info::details()` exposes individual failures,
each with a `code`, `path`, and `message`. Paths use RFC 6901 JSON Pointer
notation in every format: `/server/ports/1` identifies an array element, `/`
inside a key is escaped as `~1`, and `~` as `~0`. An empty path denotes the root.
A single failure retains its specific summary code; multiple failures use
`conversion_error` as the summary while preserving every individual code.
`type_mismatch` denotes an incompatible input node type, `invalid_value` an
invalid scalar or rejected custom conversion, and `value_out_of_range` a
valid number that does not fit the destination. Properties values are text,
so malformed numeric text is `invalid_value`, not a node type mismatch.
For example:

```cpp
if (!result) {
    for (const auto& issue : result.error().details()) {
        if (issue.code == sculk::reflection::error_code::missing_field) {
            std::cerr << "Missing: " << issue.path << '\n';
        } else {
            std::cerr << issue.path << ": " << issue.message << '\n';
        }
    }
}
```

A failed deserialization can partially modify the
destination. libjsonc uses `JSONC_USE_EXPECTED`; all translation units sharing
libjsonc types must use consistent configuration. The library does not use
exceptions for ordinary error handling; allocation and user callback
exceptions are not caught.

File saves use a temporary file before replacing the destination. Filesystem
replacement does not guarantee crash durability or preservation of metadata.

## Building tests

Tests are optional. For example, enable all current formats:

```sh
cmake -S . -B build -DREFLECTION_BUILD_TESTS=ON \
  -DREFLECTION_ENABLE_JSON=ON -DREFLECTION_ENABLE_JSONC=ON \
  -DREFLECTION_ENABLE_YAML=ON -DREFLECTION_ENABLE_TOML=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Releasing

Update the CMake project version and add a matching `## [MAJOR.MINOR.PATCH]`
section to [CHANGELOG.md](CHANGELOG.md), then push a `vMAJOR.MINOR.PATCH` tag.
The release workflow runs the cross-platform tests before publishing a GitHub
Release with the complete changelog as its notes.

## License

[MPL-2.0](LICENSE).
