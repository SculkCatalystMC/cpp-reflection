# Reflection

[English](README.md)

Reflection 是一个 **C++23 纯头反射库**，用于在 C++ 结构与结构化数据或文件之间进行映射。
反射核心和格式适配层均为纯头代码；具体格式可以依赖需要编译和链接的外部后端。

使用普通 C++ 聚合类型定义结构，通过按需启用的格式适配层读写数据。各格式相互独立、默认
关闭；后续可以增加新的适配层和后端，而不必让核心依赖所有格式。

## 支持的格式

| 格式                        | 后端                                                          | 后端类型 | CMake 选项                | CMake 目标               |
| --------------------------- | ------------------------------------------------------------- | -------- | ------------------------- | ------------------------ |
| JSON                        | [simdjson](https://github.com/simdjson/simdjson) 5.4.1        | 静态库   | `REFLECTION_ENABLE_JSON`  | `reflection::json`       |
| JSON with Comments（JSONC） | [libjsonc](https://github.com/SculkCatalystMC/libjsonc) 2.1.0 | 纯头文件 | `REFLECTION_ENABLE_JSONC` | `reflection::jsonc`      |
| YAML                        | [libfyaml](https://github.com/pantoniou/libfyaml) 1.0.0-rc2   | 静态库   | `REFLECTION_ENABLE_YAML`  | `reflection::yaml`       |
| TOML                        | [toml11](https://github.com/ToruNiina/toml11) 4.4.0           | 静态库   | `REFLECTION_ENABLE_TOML`  | `reflection::toml`       |
| Properties                  | 内置                                                          | 纯头文件 | 始终可用                  | `reflection::reflection` |

**后端类型**描述格式实现的提供方式：

- **纯头：**通过头文件使用后端，无需单独编译或链接后端库。
- **静态库：**后端需要编译并静态链接。启用 JSON、YAML 或 TOML 时需要构建对应后端，
  但运行时不需要单独提供后端动态库。
- **内置：**Properties 由本库自身实现，不依赖外部后端。

外部格式选项默认均为 `OFF`，核心目标 `reflection::reflection` 不依赖任何外部后端。
目前仅实现表中列出的格式；后续支持新格式时可继续扩充表格。

## 环境与集成

- C++23，以及支持的 MSVC、Clang 或 GCC 编译器。
- 使用项目 CMake 配置时需要 CMake 3.20 或更高版本；启用的后端可能有额外构建要求。
- 启用 YAML 时，需要 C 编译器来构建 libfyaml。

添加项目之前，启用需要的格式：

```cmake
include(FetchContent)

set(REFLECTION_ENABLE_JSON ON CACHE BOOL "")
set(REFLECTION_ENABLE_JSONC ON CACHE BOOL "")
set(REFLECTION_ENABLE_YAML ON CACHE BOOL "")
set(REFLECTION_ENABLE_TOML ON CACHE BOOL "")

FetchContent_Declare(
    reflection
    GIT_REPOSITORY https://github.com/SculkCatalystMC/cpp-reflection.git
    GIT_TAG main # 为保证构建可复现，建议固定提交或发布版本。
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

不需要的格式选项和目标可以省略。仅使用纯头核心时链接 `reflection::reflection`。
CMake 会拉取已启用的后端，并将需要编译的后端构建为静态库。

配置构建后，可通过 `cmake --install build --prefix <prefix>` 安装。消费工程使用
`find_package(reflection CONFIG REQUIRED)`，然后链接核心目标或安装时已启用的格式目标。
安装始终包含共享核心及 Properties 头文件，外部格式仅包含配置时启用的适配层头文件。更改启用的格式后，
请使用新的安装前缀：CMake 不会删除之前安装留下的文件。

## JSON

JSON 适合严格 JSON 数据和文件。适配层直接使用 simdjson，不经过 JSONC 文档模型。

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

`json::deserialize` 读取到已有对象；`json::load_file` 和 `json::save_file` 读写文件。
`serialize<true>` 和 `save_file<true>` 可递归排序对象键。JSON 拒绝注释、尾逗号、尾随内容、
无效 UTF-8 和非有限数。默认忽略未知字段，可通过
`deserialization_options::check_unknown_fields` 开启严格检查。缺失或为 null 的 optional
字段会重置，包含 `std::monostate` 的 variant 选择该类型，其他字段保留原值；默认省略值为 null 的对象键，可通过
`serialization_options::keep_null` 保留。

各格式分别提供 `serialization_options` 和 `deserialization_options`。JSON 默认使用数字
表示枚举并输出紧凑文本，可用 `enum_cast_prefer_string`、`indent` 和 `ensure_ascii`
调整；JSONC、YAML 和 TOML 默认优先使用枚举名称。
显式传入 `json::load_options` 或 `yaml::load_options` 可使用与 JSONC 类似的创建和回写
策略；默认 `always_rewrite` 可能替换无效输入。不传该选项的简单加载接口只读文件。

该适配层支持基础类型、聚合类型、包装类型、optional、variant、tuple、pair 及符合接口要求的
序列和关联容器。映射键可以双向转换为字符串。可特化 `json::serializer<T>` 指定自定义类型
的表示，其 `to_string` 和 `from_string` 也可用于映射键。JSON 不保留注释。

## JSON with Comments

JSONC 面向需要处理注释的配置文件，支持 `annotated` 注释、字段名格式化、
自定义 `jsonc::serializer<T>` 以及可配置的解析与回写行为。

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
    sculk::reflection::jsonc::load_options options{};
    options.rewrite_condition =
        sculk::reflection::jsonc::load_options::policy::never_rewrite;
    options.create_if_missing = false;

    auto result = sculk::reflection::jsonc::load_file(config, "config.jsonc", options);
    if (!result) {
        std::cerr << result.error() << '\n';
        return 1;
    }
}
```

`jsonc::serialize` 返回 libjsonc 文档，`jsonc::deserialize` 从该文档读取；
`load_file` 和 `save_file` 读写文件。启用注释处理时，保存可以合并已有文档的注释。

**注意：**`jsonc::load_options::rewrite_condition` 默认为 `always_rewrite`。加载失败时，
无效文件可能被当前值重写。若加载时不能修改文件，请设置为 `never_rewrite`。
`save_file` 是主动写入，不受此加载策略控制。

## YAML

包含 `<sculk/reflection/yaml/reflection.hpp>`，使用 `yaml::parse<T>`、
`yaml::deserialize`、`yaml::serialize`、`yaml::load_file` 或 `yaml::save_file`。
适配层支持聚合类型、`renamed`、`annotated`、`ranged`、`dispatcher`、枚举、基础类型、
字符串、optional、variant、tuple、pair 及符合接口要求的序列和关联容器；映射键支持双向
转换为字符串的类型。可特化 `yaml::serializer<T>` 进行自定义转换。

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

保存已有 YAML 时，简单修改保留原文；其他修改可能规范化格式并展开别名。注释按已有键和
未改变的序列元素匹配；改变的标量元素不继承旧注释，对象元素按值或位置匹配以尽可能保留
字段注释。无法验证结果时返回错误，不覆盖原文件。

YAML 输入解析别名和合并键，支持与目标类型兼容的标准标量、序列和映射标签。
使用 `yaml::tagged<T>` 可保留自定义标签及其类型化值；`tag` 使用 YAML 标签语法，
例如 `!count` 或 `!<tag:example.org,2026:x>`。
对于循环别名或任意 YAML 节点，可解析为 `yaml::document`：它持有 libfyaml 文档，
通过借用的 `native_handle()` 编辑。加载和保存 `yaml::document` 使用文档自身的注释，
不另外合并目标文件的注释。普通反射值类型无法表示循环别名，未知标签需要
`tagged<T>` 或 `document`。单文档接口拒绝多文档，可使用 `yaml::parse_all<T>` 和
`yaml::serialize_all` 处理文档流。支持十进制、十六进制、八进制和二进制整数、
数字分隔符、带符号十进制浮点数以及 `.inf`、`.nan`。

## TOML

启用 `REFLECTION_ENABLE_TOML`、链接 `reflection::toml`，并包含
`<sculk/reflection/toml/reflection.hpp>`。`parse`、`deserialize`、`serialize`、
`load_file` 和 `save_file` 支持以聚合类型或符合要求的映射作为文档根节点；嵌套支持聚合类型、
数组、映射、tuple、pair、枚举、`optional`、`variant` 以及 `renamed`、`annotated`、
`ranged`、`dispatcher`。日期时间使用 toml11 的 `toml::local_date`、
`toml::local_time`、`toml::local_datetime` 和 `toml::offset_datetime`。
支持符合接口要求的序列和关联容器，可特化 `toml::serializer<T>` 进行自定义转换。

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

TOML 没有 null：缺失的 optional 重置，包含 `std::monostate` 的缺失 variant 选择它；
空字段序列化时省略，数组元素为空则报错。整数必须在有符号 64 位范围内。字段反序列化失败时
保留原值，继续处理其他字段并汇总错误；默认忽略未知字段。序列化和反序列化分别提供选项，
并支持自定义键格式化器。浮点数输出使用双精度，无法准确表示的 `long double` 会报错；
超过 9 位的小数秒也会报错，不会静默截断。

保存已有文件时按键和未改变的数组元素匹配注释，对象元素还可按位置匹配。已有键的注释以文件
为准，包括无注释的情况；无法安全保留注释时返回错误而不覆盖文件。回写可能规范化格式。
对于 `[[array-of-tables]]`，若序列有 `annotated` 而元素没有，则首个表头的注释读取为
序列注释。简单加载接口只读文件；`load_options` 提供创建和回写策略，默认 `always_rewrite`。

## Properties

包含 `<sculk/reflection/properties/reflection.hpp>`，使用 `properties::parse`、
`deserialize`、`serialize`、`load_file` 和 `save_file`；链接 `reflection::reflection`，
无需外部依赖。根对象为平坦聚合类型，字段支持字符串、布尔、有限数值、枚举、optional、
variant 及 `renamed`、`annotated`、`ranged`、`dispatcher`；不支持容器或嵌套对象。
可特化 `properties::serializer<T>`，通过 `to_string` 和 `from_string` 将自定义字段
双向转换为单个属性值。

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

文件使用 UTF-8，支持常见转义、Unicode 代理对、续行和注释；重复键以后一个值为准。
解析后的值均为字符串，再转换为字段类型。空 optional 写成 `key=`，读取空值时重置，
所以 `optional<string>` 无法区分空字符串和空值。variant 遇空值时优先选择 monostate；
其他情况按声明顺序尝试，不写入类型标记，有歧义时不能保证回读类型不变。

读取并回写有效文件时保留键注释、尾部注释和未知键；用户删除的注释不会被默认注释覆盖。
新建文件使用 `annotated` 的默认注释。回写可能规范化属性格式。`load_options` 默认
`always_rewrite`，可能替换语法错误的输入；使用 `never_rewrite` 可禁止回写。
前导空白后的 `#` 或 `!` 开始独立注释行；键值行中的 `#` 和 `!` 是值的一部分，不是行尾
注释。独立注释及空行归属于下一个键，最后一个键之后的注释归文件尾部。重复键回写时合并为
一个键，重复条目前的注释会合并保留。反序列化字段失败时不会覆盖该字段的已有注释。

## 反射与错误处理

三种格式均支持备选类型可默认构造的 `std::variant`。反序列化时优先选择与输入标量类型
匹配的备选类型，再按声明顺序尝试其他类型；YAML 同时考虑引号和显式标签。输出不包含类型
标记，因此有歧义的备选类型不保证回读后索引不变。包含 `std::monostate` 时，null 和缺失
字段优先匹配该类型；默认省略 null 对象键，开启 `keep_null` 可保留。

字段转换失败时，反射对象会收集错误并继续处理其他字段。失败的标量和容器字段保留原值，
成功的字段（包括嵌套对象中的字段）会更新；输入语法错误可能中断解析。JSON 和 YAML 为
保留失败前的值，会复制已有 optional、序列和 tuple，因此这些值需要可复制构造和移动赋值；
JSONC 的 tuple 也有相同要求。

四种格式的转换与文件接口都允许传入自定义字段名格式化器：接收 `std::string_view`，
返回字符串，递归作用于反射字段，但不改变映射键；`renamed` 使用显式指定的名称。
JSON 和 YAML 会对格式化后的字段名冲突返回错误。例如：

```cpp
auto format = [](std::string_view key) { return "cfg_" + std::string(key); };
auto text = sculk::reflection::json::serialize(config, format);
auto result = sculk::reflection::json::load_file(config, "config.json", format,
    sculk::reflection::json::deserialization_options{},
    [](std::string_view invalid_input) { /* 保存或报告原始输入 */ });
auto saved = sculk::reflection::json::save_file(config, "config.json", format,
    sculk::reflection::json::serialization_options{},
    [](std::string_view diagnostic) { /* 报告错误 */ });
```

加载回调在非空原文解析或转换失败时接收原文；无论是否回写（包括 `never_rewrite`），
都在回写前调用。文件不存在、空输入、I/O 或回写失败时不调用加载回调，所有错误仍需
检查返回的 `std::expected`。保存回调在序列化、合并或 I/O 失败时接收返回的错误诊断；
也可以向任一文件操作传入接受 `(std::string_view diagnostic,
std::optional<std::string_view> input)` 的回调，处理包括文件 I/O 和回写在内的所有错误。
加载时只要成功读取文件就提供原文（即使为空）；保存错误或读取失败时原文为空。
如果解析失败后回写也失败，回调会调用两次。视图仅在回调期间有效，需要时应复制；
回调抛出的异常向上传播。

普通聚合字段无需注册。简单聚合类型最多支持 100 个字段，不支持基类、C 数组、引用字段、
位字段或联合体。可移植的字段名提取要求类型具有外部链接；局部类型或匿名命名空间中的类型
不具备可移植性。

枚举名称通过编译器签名提取，可使用 `sculk::reflection::enum_traits` 自定义。
不同格式支持的包装类型和容器有所区别，详见各格式章节。

公开转换和文件接口返回 `std::expected`，使用结果前应先检查。反序列化失败时目标对象可能
已被部分修改。libjsonc 使用 `JSONC_USE_EXPECTED`；共享 libjsonc 类型的所有翻译单元必须
使用一致配置。本库不依赖异常处理普通错误，也不捕获分配异常和用户回调异常。

保存文件时先写入临时文件再替换目标；文件系统替换不保证断电持久性或保留文件元数据。

## 构建测试

测试默认关闭。以下示例启用当前全部格式：

```sh
cmake -S . -B build -DREFLECTION_BUILD_TESTS=ON \
  -DREFLECTION_ENABLE_JSON=ON -DREFLECTION_ENABLE_JSONC=ON \
  -DREFLECTION_ENABLE_YAML=ON -DREFLECTION_ENABLE_TOML=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## 发布

更新 CMake 项目版本，并在 [CHANGELOG.md](CHANGELOG.md) 中添加对应的
`## [MAJOR.MINOR.PATCH]` 章节，然后推送 `vMAJOR.MINOR.PATCH` 标签。
发布工作流会先运行跨平台测试，全部通过后创建 GitHub Release，并将完整更新日志作为发布说明。

## 开源协议

[MPL-2.0](LICENSE)。
