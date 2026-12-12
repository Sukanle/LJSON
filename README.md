# LJSON-m

> LJSON, the JSON5 parser/printer and number↔string engine, through a C++23 module.

**English** · [简体中文](README.zh.md) · [Upstream](https://github.com/Sukanle/LJSON) · [Releases](https://github.com/Sukanle/LJSON-m/releases) · [mcpp](https://github.com/mcpp-community/mcpp) · [Index](https://github.com/mcpplibs/mcpp-index) · [mwrap](https://github.com/mcpplibs/mwrap)

[![C++23](https://img.shields.io/badge/C%2B%2B-23-blue.svg)](https://en.cppreference.com/w/cpp/23)
[![License](https://img.shields.io/badge/license-Apache--2.0.svg)](LICENSE)
[![mwrap](https://img.shields.io/badge/mwrap-third--party-blue)](https://github.com/mcpplibs/mwrap)
[![CI](https://github.com/Sukanle/LJSON-m/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/Sukanle/LJSON-m/actions/workflows/ci.yml)

LJSON is one library with two engines: a JSON5 parser/printer with seven parse modes and four
print modes, and a fast bidirectional number↔string engine. It is written in C99, has no
third-party dependency and needs no SIMD. This package builds LJSON 5.0.6 with mcpp and gives it
a C++23 module interface; the implementation is the vendored upstream source under
`upstream/ljson/`, not a `compat.*` package.

The wrapper keeps the upstream names. Functions with external linkage — `json_parse_common`,
`json_get_object_item`, `json_print_common`, `jnum_dtoa`, … — are exported globally. The
headers' `static inline` API has internal linkage and cannot be exported by name, so
`json_parse_str`, `json_print_format`, `json_create_int`, the typed `json_add_*` helpers and the
rest keep their upstream names and signatures in `sukanle::mwrap::ljson`, each calling upstream's
own inline body. The object-like macros (`JSON_VERSION`, `JSON_SAX_APIS_SUPPORT`) are constants in
`sukanle::mwrap::ljson::macros`, re-exported by the root module.

## Modules

- `import sukanle.mwrap.ljson;` — the JSON engine and the `jnum` numeric engine, and the macro module below
- `import sukanle.mwrap.ljson.macros;` — `JSON_VERSION`, `JSON_SAX_APIS_SUPPORT` in `sukanle::mwrap::ljson::macros`

## Quick start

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

The parse APIs take a writable `char*`, never a string literal: reuse mode (mode 3) rewrites the
buffer in place so strings point into it.

The package is not in mcpp-index yet, so it is used by repository and release tag. Once it is
registered the dependency is `sukanle.mwrap.ljson = "5.0.6"` and the template is
`mcpp new app --template sukanle.mwrap.ljson@5.0.6`.

## API map

| Upstream | Through the module |
|---|---|
| `json_object`, `json_items_t`, `json_mem_t`, `jnum_type_t`, `JSON_*` enumerators | global, same names |
| `json_parse_common`, `json_get_object_item`, `json_print_common`, `json_sax_print_value`, `jnum_parse_num`, … | global, same names |
| `json_parse_str`, `json_print_format`, `json_create_*`, `json_add_*`, `json_get_*_value`, `jnum_atoi`, … (`static inline`) | `sukanle::mwrap::ljson::` + same name |
| `json_array_append_null`, `json_object_append_*`, `json_sax_print_array_start`, … (function-like macros) | `sukanle::mwrap::ljson::` + same name, as functions |
| `JSON_VERSION`, `JSON_SAX_APIS_SUPPORT` (object-like macros) | `sukanle::mwrap::ljson::macros::` + same name |

A unit that also includes `json.h` or `jnum.h` puts every `#include` before the first `import`
(GCC refuses a header after an import that already declared its entities). Such a unit sees the
header's own static inline API and macros, and the module's namespace API next to it; they do not
collide.

Two upstream macro aliases are corrected in the adaptation: `json_sax_print_array_null` and
`json_sax_print_object_null` call `json_sax_print_null` with the two arguments it declares
(upstream's macros pass a third, so using them in C or C++ does not compile).

## Features

Upstream is speed first: comments and single-quoted/unquoted keys are off. A feature compiles the
vendor source with the upstream switch set, for the package and its consumers.

| Feature | Define | Effect |
|---|---|---|
| `json5-comments` | `JSON_PARSE_SKIP_COMMENT=1` | accept C-style comments |
| `json5-special-quotes` | `JSON_PARSE_SPECIAL_QUOTES=1` | accept single-quoted and unquoted keys |
| `json5-full` | implies both | the two JSON5 switches with the largest hot-path cost |
| `empty-key` | `JSON_PARSE_EMPTY_KEY=1` | accept empty-string keys |
| `small-lut` | `USING_SMALL_LUT=1` | about 5 KB less code in the number engine |
| `error-print` | `JSON_ERROR_PRINT_ENABLE=1` | print parse errors to stderr |

```toml
sukanle.mwrap.ljson = { version = "5.0.6", features = ["json5-full"] }
```

## Build and test

```sh
mcpp build
mcpp test
python3 tools/gen_exports.py --check   # every public name of the two headers
python3 tools/test_features.py         # a consumer per feature
python3 tools/test_template.py         # render, build and run templates/basic
```

The module units `src/ljson.cppm`, `src/inline.cpp`, `src/macros.cppm` and the link test
`tests/surface_link_test.cpp` are generated from `json.h` and `jnum.h` by `tools/gen_exports.py`;
change the generator, not the units. The link test takes the address of every exported and adapted
function through its exact type, so a declaration without a definition fails the build.

## Known upstream behavior

LJSON 5.0.6 can abort while freeing a partially built tree on some malformed inputs, for example
an unquoted key while `json5-special-quotes` is off. This is the vendored upstream's parse-error
path, not a module change. Validate untrusted input, or turn on `json5-full` where those forms are
intended to be valid; valid documents, and the malformed forms tested here, return `nullptr`.

## Version

The package version is the LJSON version, `5.0.6`, from commit `d2f329c` (2026-11-09). A wrapper
fix appends a revision: `5.0.6.1`. Upstream source, license and checksums are in
`upstream/ljson/upstream.toml`.

## License

The wrapper is [Apache-2.0](LICENSE) ([NOTICE](NOTICE)). LJSON is MIT; its license, READMEs and
source are kept in `upstream/ljson/` and deployed beside programs built with the package.
