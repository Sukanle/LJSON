# LJSON-m

> 通过 C++23 模块使用 LJSON：JSON5 解析/打印引擎与数字↔字符串引擎。

**简体中文** · [English](README.md) · [上游](https://github.com/Sukanle/LJSON) · [发布](https://github.com/Sukanle/LJSON-m/releases) · [mcpp](https://github.com/mcpp-community/mcpp) · [Index](https://github.com/mcpplibs/mcpp-index) · [mwrap](https://github.com/mcpplibs/mwrap)

[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)](https://en.cppreference.com/w/cpp/23)
[![License](https://img.shields.io/badge/license-Apache--2.0.svg)](LICENSE)
[![mwrap](https://img.shields.io/badge/mwrap-third--party-blue)](https://github.com/mcpplibs/mwrap)
[![CI](https://github.com/Sukanle/LJSON-m/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Sukanle/LJSON-m/actions/workflows/ci.yml)

LJSON 是一个库、两个引擎：支持 7 种 parse 模式与 4 种 print 模式的 JSON5 解析/打印引擎，
以及双向高速 number↔string 引擎。它使用 C99 编写，没有第三方依赖，也不需要 SIMD。本包用
mcpp 构建 LJSON 5.0.6，并提供 C++23 模块接口；实现是 `upstream/ljson/` 中 vendored 的上游源码，
不是 `compat.*` 包。

wrapper 保留上游名称。具有外部链接的函数——`json_parse_common`、`json_get_object_item`、
`json_print_common`、`jnum_dtoa` 等——以原名在全局作用域导出。头文件中的 `static inline`
API 具有内部链接，无法按名称导出，因此 `json_parse_str`、`json_print_format`、
`json_create_int`、各类型 `json_add_*` 等保留上游名称与签名，放在
`sukanle::mwrap::ljson` 中，并调用上游自己的 inline 实现。对象式宏（`JSON_VERSION`、
`JSON_SAX_APIS_SUPPORT`）是 `sukanle::mwrap::ljson::macros` 中的常量，由根模块重新导出。

## 模块

- `import sukanle.mwrap.ljson;` —— JSON 引擎与 `jnum` 数字引擎，并重新导出下面的宏模块
- `import sukanle.mwrap.ljson.macros;` —— `sukanle::mwrap::ljson::macros` 中的 `JSON_VERSION`、`JSON_SAX_APIS_SUPPORT`

## 快速开始

```toml
[dependencies]
sukanle.mwrap.ljson = { git = "https://github.com/Sukanle/LJSON-m.git", tag = "mwrap-5.0.6" }
```

```cpp
import std;
import sukanle.mwrap.ljson;

namespace ljson = sukanle::mwrap::ljson;

int main() {
    char text[] = R"({"name":"LJSON","tags":["json5","fast",],"mask":0xCAFE})";

    json_object* root = ljson::json_parse_str(text, std::strlen(text));
    if (!root) return 1;

    json_object* name = json_get_object_item(root, "name", nullptr);
    std::println("{} {:#x}", name->value.vstr,
                 ljson::json_get_hex_value(json_get_object_item(root, "mask", nullptr)));

    std::size_t length = 0;
    char* printed = ljson::json_print_format(root, json_item_total_get(root), &length, nullptr);
    std::println("{}", printed);
    json_memory_free(printed);
    json_del_object(root);
}
```

parse API 接收可写的 `char*`，不要传字符串字面量：reuse 模式（模式 3）会原地改写缓冲区，
字符串值直接指向该缓冲区。

本包尚未进入 mcpp-index，因此通过仓库和 release tag 使用。注册之后依赖写作
`sukanle.mwrap.ljson = "5.0.6"`，模板为 `mcpp new app --template sukanle.mwrap.ljson@5.0.6`。

## API 映射

| 上游 | 通过模块 |
|---|---|
| `json_object`、`json_items_t`、`json_mem_t`、`jnum_type_t`、`JSON_*` 枚举值 | 全局，原名 |
| `json_parse_common`、`json_get_object_item`、`json_print_common`、`json_sax_print_value`、`jnum_parse_num` 等 | 全局，原名 |
| `json_parse_str`、`json_print_format`、`json_create_*`、`json_add_*`、`json_get_*_value`、`jnum_atoi` 等（`static inline`） | `sukanle::mwrap::ljson::` + 原名 |
| `json_array_append_null`、`json_object_append_*`、`json_sax_print_array_start` 等（函数式宏） | `sukanle::mwrap::ljson::` + 原名，作为函数提供 |
| `JSON_VERSION`、`JSON_SAX_APIS_SUPPORT`（对象式宏） | `sukanle::mwrap::ljson::macros::` + 原名 |

同一翻译单元若还要 `#include` `json.h` 或 `jnum.h`，所有 `#include` 必须放在第一个 `import`
之前（GCC 不接受在已声明同名实体的 import 之后再包含头文件）。这种单元可以直接使用头文件里
的 static inline API 和宏，模块的 namespace API 与它们并存，不会冲突。

适配层修正了两个上游宏别名：`json_sax_print_array_null` 与 `json_sax_print_object_null` 按
`json_sax_print_null` 声明的两个参数调用（上游宏多传了一个参数，在 C 或 C++ 中都无法编译）。

## Features

上游以速度优先：注释与单引号/无引号 key 默认关闭。feature 会为 vendored 源码设置上游开关，
并作用于本包及其消费者。

| Feature | 宏 | 作用 |
|---|---|---|
| `json5-comments` | `JSON_PARSE_SKIP_COMMENT=1` | 接受 C 风格注释 |
| `json5-special-quotes` | `JSON_PARSE_SPECIAL_QUOTES=1` | 接受单引号和未加引号的 key |
| `json5-full` | 蕴含以上两个 | 打开热路径代价最大的两个 JSON5 开关 |
| `empty-key` | `JSON_PARSE_EMPTY_KEY=1` | 接受空字符串 key |
| `small-lut` | `USING_SMALL_LUT=1` | 数字引擎约减少 5 KB 代码 |
| `error-print` | `JSON_ERROR_PRINT_ENABLE=1` | 将解析错误打印到 stderr |

```toml
sukanle.mwrap.ljson = { version = "5.0.6", features = ["json5-full"] }
```

## 构建与测试

```sh
mcpp build
mcpp test
python3 tools/gen_exports.py --check   # 审计两个头文件的全部公开名称
python3 tools/test_features.py         # 每个 feature 的消费者
python3 tools/test_template.py         # 渲染、构建并运行 templates/basic
```

模块单元 `src/ljson.cppm`、`src/inline.cpp`、`src/macros.cppm` 以及链接测试
`tests/surface_link_test.cpp` 由 `tools/gen_exports.py` 从 `json.h` 与 `jnum.h` 生成；修改生成器，
不要直接编辑这些单元。链接测试按精确类型取每个导出函数与适配函数的地址，缺少定义会在链接期失败。

## 已知上游行为

LJSON 5.0.6 对部分非法输入在释放半成品树时可能 abort，例如在 `json5-special-quotes` 关闭时
使用未加引号的 key。这是 vendored 上游的解析错误路径，不是模块改动。处理不可信输入时请先校验，
或按需打开 `json5-full`；合法文档以及测试覆盖的非法形式会正常返回 `nullptr`。

## 版本

包版本跟随 LJSON 版本 `5.0.6`，对应 commit `d2f329c`（2026-11-09）。wrapper 修复追加修订号：
`5.0.6.1`。上游源码、许可证与校验和见 `upstream/ljson/upstream.toml`。

## 许可证

wrapper 使用 [Apache-2.0](LICENSE)（[NOTICE](NOTICE)）。LJSON 使用 MIT；其许可证、README 与源码
保留在 `upstream/ljson/`，并随使用本包的程序一起部署。
