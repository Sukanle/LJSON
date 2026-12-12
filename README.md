# LJSON

> LJSON, the JSON5 parser/printer and number↔string engine, through a C++23 module.

**English** · [简体中文](README.zh.md) · [Upstream](https://github.com/Sukanle/LJSON) · [Releases](https://github.com/Sukanle/LJSON/releases) · [mcpp](https://github.com/mcpp-community/mcpp) · [Index](https://github.com/mcpplibs/mcpp-index) · [mwrap](https://github.com/mcpplibs/mwrap)

[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)](https://en.cppreference.com/w/cpp/23) [![License](https://img.shields.io/badge/license-Apache--2.0.svg)](LICENSE) [![mwrap](https://img.shields.io/badge/mwrap-third--party-blue)](https://github.com/mcpplibs/mwrap) [![CI](https://github.com/Sukanle/LJSON/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Sukanle/LJSON/actions/workflows/ci.yml)

LJSON is one library with two engines: a JSON5 parser/printer with seven parse modes and four print modes, and a fast bidirectional number↔string engine. It is written in C99, has no third-party dependency and needs no SIMD. This package builds LJSON 5.0.6 with mcpp and offers two layers: an RAII/STL C++ API in `skl.ljson`, and the raw C interface in `skl.mwrap.ljson`. The implementation is the vendored upstream source under `packages/ljson/upstream/ljson/`, not a `compat.*` package.

The C interface keeps the upstream names. Functions with external linkage — `json_parse_common`, `json_get_object_item`, `json_print_common`, `jnum_dtoa`, … — are exported globally. The headers' `static inline` API has internal linkage and cannot be exported by name, so `json_parse_str`, `json_print_format`, `json_create_int`, the typed `json_add_*` helpers and the rest are adapted as global functions with the same names and signatures. The object-like macros (`JSON_VERSION`, `JSON_SAX_APIS_SUPPORT`) are global constants.

## Modules

- `import skl.ljson;` — the C++ API: `Document`, `Value`, `Pool`, SAX events and the `jnum` helpers; it re-exports the C interface below
- `import skl.mwrap.ljson;` — the C interface alone: the upstream `json_*`/`jnum_*` names
- `import skl.mwrap.ljson.macros;` — global `JSON_VERSION`, `JSON_SAX_APIS_SUPPORT` constants

## Quick start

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

`Document` owns the tree; `Value` is a non-owning view and becomes invalid when its owner is destroyed. `Document::parse` copies the input, so a string literal is safe. For zero-copy reuse use `Pool::parse_reuse`, which moves the buffer into the document.

The package is not in mcpp-index yet, so it is used by repository and release tag. Once it is registered the dependency is `skl.ljson = "5.0.6"` and the template is `mcpp new app --template skl.ljson@5.0.6`.

## C++ API

- `Document`: RAII owner. `parse`/`parse_file` return `ParseResult<Document>` (`std::expected<Document, ParseError>`); also `make_null/array/object`, `root`, `to_string`, `write_file`, move-only.
- `ParseError`: `kind()` (`InvalidJson`, `IoError`, `OutOfMemory`, `Unknown`), `offset()` and `message()`; the latter two are reserved until the C parser reports them.
- `Value`: type checks, typed `as_*` getters returning `std::optional`, `find`/`at`/`operator[]`, `items`, `keys`, and mutation through `append_*`, `set_*`, `erase`, `clear`.
- `Pool`: RAII `json_mem_t`; `parse`, `parse_file`, `parse_reuse` return `ParseResult<Document>`; `refresh`, `memory_usage`. Documents keep the pool alive.
- SAX: `parse_sax` and `parse_sax_file` take `std::function<bool(const SaxEvent&)>` and return `ParseResult<void>`.
- `jnum`: `parse_number`, `format_int`, `format_long`, `format_hex`, `format_double`.

## C interface map

| Upstream                                                                                                                   | Through the module                 |
| -------------------------------------------------------------------------------------------------------------------------- | ---------------------------------- |
| `json_object`, `json_items_t`, `json_mem_t`, `jnum_type_t`, `JSON_*` enumerators                                           | global, same names                 |
| `json_parse_common`, `json_get_object_item`, `json_print_common`, `json_sax_print_value`, `jnum_parse_num`, …              | global, same names                 |
| `json_parse_str`, `json_print_format`, `json_create_*`, `json_add_*`, `json_get_*_value`, `jnum_atoi`, … (`static inline`) | global, same names                 |
| `json_array_append_null`, `json_object_append_*`, `json_sax_print_array_start`, … (function-like macros)                   | global, same names, as functions   |
| `JSON_VERSION`, `JSON_SAX_APIS_SUPPORT` (object-like macros)                                                               | global constants of the same names |

Importing `skl.mwrap.ljson` is enough: every adapted static-inline name is a global function, so `json_parse_str(...)`, `jnum_dtoa(...)` and the rest are called without a namespace. `skl.ljson` re-exports this interface.

The module and the C headers do not mix for the adapted names: `json.h` defines them as C-linkage `static inline` functions, while the module exports C++-linkage global functions with the same names. Use the module, not `json.h`/`jnum.h`, when importing it.

Two upstream macro aliases are corrected in the adaptation: `json_sax_print_array_null` and `json_sax_print_object_null` call `json_sax_print_null` with the two arguments it declares (upstream's macros pass a third, so using them in C or C++ does not compile).

## Features

Upstream is speed first: comments and single-quoted/unquoted keys are off. A feature compiles the vendor source with the upstream switch set, for the package and its consumers.

| Feature                | Define                        | Effect                                                |
| ---------------------- | ----------------------------- | ----------------------------------------------------- |
| `json5-comments`       | `JSON_PARSE_SKIP_COMMENT=1`   | accept C-style comments                               |
| `json5-special-quotes` | `JSON_PARSE_SPECIAL_QUOTES=1` | accept single-quoted and unquoted keys                |
| `json5-full`           | implies both                  | the two JSON5 switches with the largest hot-path cost |
| `empty-key`            | `JSON_PARSE_EMPTY_KEY=1`      | accept empty-string keys                              |
| `small-lut`            | `USING_SMALL_LUT=1`           | about 5 KB less code in the number engine             |
| `error-print`          | `JSON_ERROR_PRINT_ENABLE=1`   | print parse errors to stderr                          |

```toml
skl.ljson = { version = "5.0.6", features = ["json5-full"] }
```

## Project structure

The repository is an mcpp workspace; the package is the `packages/ljson` member. Its modules, C implementation, headers, tests, template and license files travel together, so a published archive is self-contained.

```text
LJSON/
├── mcpp.toml                  workspace: members = ["packages/ljson"]
├── packages/ljson/
│   ├── mcpp.toml              package skl.ljson
│   ├── README.md              package overview
│   ├── modules/               ljson.cppm (C++), mwrap_ljson.cppm (C), macros.cppm
│   ├── src/                   ljson.cpp (C++), mwrap_ljson.cpp (C adapters)
│   ├── include/ljson/         json.h, jnum.h
│   ├── upstream/ljson/        vendored upstream C source and records
│   ├── tests/                 mcpp test programs
│   ├── templates/basic/       mcpp new template
│   ├── docs/skill.md          agent_skill_doc
│   └── LICENSE, NOTICE        package copies deployed with consumers
├── tools/                     export generator and release checks
└── .github/workflows/ci.yml
```

## Build and test

```sh
mcpp build
mcpp test
python3 tools/gen_exports.py --check   # every public name of the two headers
python3 tools/test_features.py         # a consumer per feature
python3 tools/test_template.py         # render, build and run packages/ljson/templates/basic
```

`packages/ljson/modules/ljson.cppm` and `packages/ljson/src/ljson.cpp` are the hand-written C++ API. The C interface units `packages/ljson/modules/mwrap_ljson.cppm`, `packages/ljson/src/mwrap_ljson.cpp`, `packages/ljson/modules/macros.cppm` and the link test `packages/ljson/tests/surface_link_test.cpp` are generated from `json.h` and `jnum.h` by `tools/gen_exports.py`; change the generator, not those units. The link test takes the address of every exported and adapted function through its exact type, so a declaration without a definition fails the build.

## Known upstream behavior

LJSON 5.0.6 can abort while freeing a partially built tree on some malformed inputs, for example an unquoted key while `json5-special-quotes` is off. This is the vendored upstream's parse-error path, not a module change. Validate untrusted input, or turn on `json5-full` where those forms are intended to be valid; valid documents, and the malformed forms tested here, return `nullptr` from the C interface and a `ParseError` from the C++ API.

## Version

The package version is the LJSON version, `5.0.6`, from commit `d2f329c` (2026-11-09). A wrapper fix appends a revision: `5.0.6.1`. Upstream source, license and checksums are in `packages/ljson/upstream/ljson/upstream.toml`.

## License

The wrapper is [Apache-2.0](LICENSE) ([NOTICE](NOTICE)). LJSON is MIT; its license, READMEs and source are kept in `packages/ljson/upstream/ljson/` and deployed beside programs built with the package.
