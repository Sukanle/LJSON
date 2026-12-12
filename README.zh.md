# LJSON

> 通过 C++23 模块使用 LJSON：JSON5 解析/打印引擎与数字↔字符串引擎。

**简体中文** · [English](README.md) · [上游](https://github.com/Sukanle/LJSON) · [发布](https://github.com/Sukanle/LJSON/releases) · [mcpp](https://github.com/mcpp-community/mcpp) · [Index](https://github.com/mcpplibs/mcpp-index) · [mwrap](https://github.com/mcpplibs/mwrap)

[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)](https://en.cppreference.com/w/cpp/23) [![License](https://img.shields.io/badge/license-Apache--2.0.svg)](LICENSE) [![mwrap](https://img.shields.io/badge/mwrap-third--party-blue)](https://github.com/mcpplibs/mwrap) [![CI](https://github.com/Sukanle/LJSON/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Sukanle/LJSON/actions/workflows/ci.yml)

LJSON 是一个库、两个引擎：支持 7 种 parse 模式与 4 种 print 模式的 JSON5 解析/打印引擎，以及双向高速 number↔string 引擎。它使用 C99 编写，没有第三方依赖，也不需要 SIMD。本包用 mcpp 构建 LJSON 5.0.6，并提供两层接口：`skl.ljson` 中的 RAII/STL C++ API，以及 `skl.mwrap.ljson` 中的原始 C 接口。实现是 `packages/ljson/upstream/ljson/` 中 vendored 的上游源码，不是 `compat.*` 包。

C 接口保留上游名称。具有外部链接的函数——`json_parse_common`、`json_get_object_item`、`json_print_common`、`jnum_dtoa` 等——以原名在全局作用域导出。头文件中的 `static inline` API 具有内部链接，无法按名称导出，因此 `json_parse_str`、`json_print_format`、`json_create_int`、各类型 `json_add_*` 等被适配为同名同签名的全局函数。对象式宏（`JSON_VERSION`、`JSON_SAX_APIS_SUPPORT`）是全局常量。

## 模块

- `import skl.ljson;` —— C++ API：`Document`、`Value`、`Pool`、SAX 事件与 `jnum` 辅助函数，并重新导出下面的 C 接口
- `import skl.mwrap.ljson;` —— 只含 C 接口：上游 `json_*`/`jnum_*` 名称
- `import skl.mwrap.ljson.macros;` —— 全局 `JSON_VERSION`、`JSON_SAX_APIS_SUPPORT` 常量

## 快速开始

```toml
[dependencies]
skl.ljson = { git = "https://github.com/Sukanle/LJSON.git", tag = "mwrap-5.0.6" }
```

```cpp
import std;
import skl.ljson;

namespace ljson = skl::ljson;

int main() {
    auto document = ljson::Document::parse(
        R"({"name":"LJSON","tags":["json5","fast",],"mask":0xCAFE})");
    if (!document) return 1;

    ljson::Value root = document->root();
    std::println("{} {:#x}", root["name"].as_string().value_or("?"),
                 root["mask"].as_uint().value_or(0));

    auto printed = document->to_string(true);
    std::println("{}", printed.value_or("(print failed)"));
}
```

`Document` 拥有整棵树；`Value` 是非拥有视图，owner 销毁后失效。`Document::parse` 会复制输入，因此可以直接传字符串字面量。需要零拷贝 reuse 时使用 `Pool::parse_reuse`，它会把缓冲区移动进文档。

本包尚未进入 mcpp-index，因此通过仓库和 release tag 使用。注册之后依赖写作 `skl.ljson = "5.0.6"`，模板为 `mcpp new app --template skl.ljson@5.0.6`。

## C++ API

- `Document`：RAII owner。`parse`/`parse_file` 返回 `ParseResult<Document>` （`std::expected<Document, ParseError>`）；另有 `make_null/array/object`、`root`、`to_string`、`write_file`，仅可移动。
- `ParseError`：`kind()`（`InvalidJson`、`IoError`、`OutOfMemory`、`Unknown`）、`offset()` 与 `message()`；后两者在 C 解析器能提供前保持为空/预留。
- `Value`：类型检查、返回 `std::optional` 的 `as_*` getter、`find`/`at`/`operator[]`、`items`、`keys`，以及 `append_*`、`set_*`、`erase`、`clear` 变更接口。
- `Pool`：RAII `json_mem_t`；`parse`、`parse_file`、`parse_reuse` 返回 `ParseResult<Document>`；`refresh`、`memory_usage`。由它产出的 Document 会保持 Pool 存活。
- SAX：`parse_sax`、`parse_sax_file` 接收 `std::function<bool(const SaxEvent&)>`，返回 `ParseResult<void>`。
- `jnum`：`parse_number`、`format_int`、`format_long`、`format_hex`、`format_double`。

## C 接口映射

| 上游                                                                                                                        | 通过模块                 |
| --------------------------------------------------------------------------------------------------------------------------- | ------------------------ |
| `json_object`、`json_items_t`、`json_mem_t`、`jnum_type_t`、`JSON_*` 枚举值                                                 | 全局，原名               |
| `json_parse_common`、`json_get_object_item`、`json_print_common`、`json_sax_print_value`、`jnum_parse_num` 等               | 全局，原名               |
| `json_parse_str`、`json_print_format`、`json_create_*`、`json_add_*`、`json_get_*_value`、`jnum_atoi` 等（`static inline`） | 全局，原名               |
| `json_array_append_null`、`json_object_append_*`、`json_sax_print_array_start` 等（函数式宏）                               | 全局，原名，作为函数提供 |
| `JSON_VERSION`、`JSON_SAX_APIS_SUPPORT`（对象式宏）                                                                         | 全局同名常量             |

导入 `skl.mwrap.ljson` 即可：所有适配后的 static inline 名称都是全局函数，`json_parse_str(...)`、`jnum_dtoa(...)` 等不需要任何命名空间前缀。`skl.ljson` 会重新导出这层接口。

模块与 C 头文件不能同时混用于这些适配名称：`json.h` 把它们定义为 C linkage 的 `static inline` 函数，而模块导出的是同名的 C++ linkage 全局函数。导入模块时请使用模块，不要再 `#include` `json.h`/`jnum.h`。

适配层修正了两个上游宏别名：`json_sax_print_array_null` 与 `json_sax_print_object_null` 按 `json_sax_print_null` 声明的两个参数调用（上游宏多传了一个参数，在 C 或 C++ 中都无法编译）。

## Features

上游以速度优先：注释与单引号/无引号 key 默认关闭。feature 会为 vendored 源码设置上游开关，并作用于本包及其消费者。

| Feature                | 宏                            | 作用                                |
| ---------------------- | ----------------------------- | ----------------------------------- |
| `json5-comments`       | `JSON_PARSE_SKIP_COMMENT=1`   | 接受 C 风格注释                     |
| `json5-special-quotes` | `JSON_PARSE_SPECIAL_QUOTES=1` | 接受单引号和未加引号的 key          |
| `json5-full`           | 蕴含以上两个                  | 打开热路径代价最大的两个 JSON5 开关 |
| `empty-key`            | `JSON_PARSE_EMPTY_KEY=1`      | 接受空字符串 key                    |
| `small-lut`            | `USING_SMALL_LUT=1`           | 数字引擎约减少 5 KB 代码            |
| `error-print`          | `JSON_ERROR_PRINT_ENABLE=1`   | 将解析错误打印到 stderr             |

```toml
skl.ljson = { version = "5.0.6", features = ["json5-full"] }
```

## 项目结构

仓库是一个 mcpp workspace，包是 `packages/ljson` 成员。模块、C 实现、头文件、测试、模板与许可证文件都随包移动，因此发布出的归档是自包含的。

```text
LJSON/
├── mcpp.toml                  workspace：members = ["packages/ljson"]
├── packages/ljson/
│   ├── mcpp.toml              包 skl.ljson
│   ├── README.md              包概览
│   ├── modules/               ljson.cppm（C++）、mwrap_ljson.cppm（C）、macros.cppm
│   ├── src/                   ljson.cpp（C++）、mwrap_ljson.cpp（C 适配）
│   ├── include/ljson/         json.h、jnum.h
│   ├── upstream/ljson/        vendored 上游 C 源码与记录
│   ├── tests/                 mcpp test 程序
│   ├── templates/basic/       mcpp new 模板
│   ├── docs/skill.md          agent_skill_doc
│   └── LICENSE、NOTICE        随消费者部署的包内副本
├── tools/                     导出生成器与发布检查
└── .github/workflows/ci.yml
```

## 构建与测试

```sh
mcpp build
mcpp test
python3 tools/gen_exports.py --check   # 审计两个头文件的全部公开名称
python3 tools/test_features.py         # 每个 feature 的消费者
python3 tools/test_template.py         # 渲染、构建并运行 packages/ljson/templates/basic
```

`packages/ljson/modules/ljson.cppm` 与 `packages/ljson/src/ljson.cpp` 是手写的 C++ API。 C 接口单元 `packages/ljson/modules/mwrap_ljson.cppm`、`packages/ljson/src/mwrap_ljson.cpp`、`packages/ljson/modules/macros.cppm` 以及链接测试 `packages/ljson/tests/surface_link_test.cpp` 由 `tools/gen_exports.py` 从 `json.h` 与 `jnum.h` 生成；修改生成器，不要直接编辑这些单元。链接测试按精确类型取每个导出函数与适配函数的地址，缺少定义会在链接期失败。

## 已知上游行为

LJSON 5.0.6 对部分非法输入在释放半成品树时可能 abort，例如在 `json5-special-quotes` 关闭时使用未加引号的 key。这是 vendored 上游的解析错误路径，不是模块改动。处理不可信输入时请先校验，或按需打开 `json5-full`；合法文档以及测试覆盖的非法形式不会触发该问题，C 接口返回 `nullptr`，C++ API 返回 `ParseError`。

## 版本

包版本跟随 LJSON 版本 `5.0.6`，对应 commit `d2f329c`（2026-11-09）。wrapper 修复追加修订号：`5.0.6.1`。上游源码、许可证与校验和见 `packages/ljson/upstream/ljson/upstream.toml`。

## 许可证

wrapper 使用 [Apache-2.0](LICENSE)（[NOTICE](NOTICE)）。LJSON 使用 MIT；其许可证、README 与源码保留在 `packages/ljson/upstream/ljson/`，并随使用本包的程序一起部署。
