---
name: skl.ljson
description: LJSON 5.0.6 as a C++23 module - an RAII/STL C++ API in import skl.ljson and the raw C interface in import skl.mwrap.ljson. Use when a project needs to parse or print JSON5, choose DOM/pool/reuse/file/SAX modes, or convert numbers with jnum.
---

# skl.ljson

LJSON parses and prints JSON5 and converts numbers to and from strings. The implementation is the upstream C99 source compiled by mcpp. The package offers two layers:

- `import skl.ljson;` — the C++ API (`skl::ljson`): RAII `Document`, non-owning `Value`, RAII `Pool`, SAX events and `jnum` helpers. It re-exports the C interface below.
- `import skl.mwrap.ljson;` — the C interface alone, under the upstream names.
- `import skl.mwrap.ljson.macros;` — global `JSON_VERSION`, `JSON_SAX_APIS_SUPPORT` constants.

Dependency:

```toml
skl.ljson = { version = "5.0.6" }
# or before the index entry exists:
skl.ljson = { git = "https://github.com/Sukanle/LJSON.git", tag = "mwrap-5.0.6" }
```

## C++ API

```cpp
import std.compat;
import skl.ljson;

using namespace skl::ljson;

int main() {
    auto document = Document::parse(
        R"({"name":"LJSON","ids":[1,2,3],"mask":0xCAFE})");
    if (!document) return 1;

    Value root = document->root();
    Value ids = root["ids"];
    for (size_t i = 0; i < ids.size(); ++i)
        std::println("{}", ids[i].as_int().value_or(0));

    auto printed = document->to_string(true);
    std::println("{}", printed.value_or("(print failed)"));
}
```

- `Document` owns a tree: `parse`, `parse_file`, `make_null/array/object`, `root`, `to_string`, `write_file`, `size`, `reset`. It is move-only and its destructor frees the tree. Parsing returns `ParseResult<Document>` (`std::expected<Document, ParseError>`); no exception is thrown for JSON syntax.
- `ParseError` reports `kind()` (`InvalidJson`, `IoError`, `OutOfMemory`, `Unknown`), `offset()` and `message()`. The C parser currently gives no position or diagnostic, so those stay empty until the C layer carries them.
- `Value` is a non-owning view: `type`, `is_*`, `size`, `as_bool/int/uint/ long/ulong/double/string/binary`, `find`, `at`, `operator[]`, `contains`, `items`, `keys`, `to_string`, `append_*`, `set_*`, `erase`, `clear`. It is invalid once its owner dies.
- `Pool` owns a `json_mem_t` and is move-only: `parse`, `parse_file`, `parse_reuse`, `refresh`, `memory_usage`. Parsing returns `ParseResult<Document>`. Documents returned by a Pool keep the pool alive; `refresh()` is only safe while no such document is in use.
- SAX: `parse_sax(text, callback)` and `parse_sax_file(path, callback)` take `std::function<bool(const SaxEvent&)>` and return `ParseResult<void>`; returning false stops parsing. Views in a `SaxEvent` are valid only for the callback.
- `jnum`: `parse_number`, `format_int`, `format_long`, `format_hex`, `format_double`.

C++ parse modes: `Document::parse` is mode 1 (malloc, copies strings), `Document::parse_file` is mode 4, `Pool::parse` is mode 2, `Pool::parse_file` is mode 5, and `Pool::parse_reuse` is mode 3 (the buffer is moved into the document). SAX is mode 6/7.

## C interface

`import skl.mwrap.ljson;` exports the C interface globally, under the upstream names: `json_object`, `json_items_t`, `json_mem_t`, `JSON_*` enumerators, `json_parse_common`, `json_get_object_item`, `json_print_common`, `json_sax_print_value`, `jnum_parse_num`, ...

The headers' `static inline` API has internal linkage and cannot be exported by name. It is adapted as global functions of the same names and signatures: `json_parse_str`, `json_fast_parse_str`, `json_reuse_parse_str`, `json_parse_file`, `json_print_format`, `json_print_unformat`, `json_fprint_format`, `json_create_*`, `json_add_*`, `json_get_*_value`, `json_set_*`, `json_sax_print_*`, `json_sax_parse_str`, `jnum_parse`, `jnum_atoi`, `jnum_dtoa`, ...

The function-like macros that only alias a function (`json_array_append_null`, `json_object_append_object`, `json_sax_print_array_start`, ...) are global functions of the same name. Object-like macros are global constants: `JSON_VERSION` (0x050006), `JSON_SAX_APIS_SUPPORT` (1).

### C program

```cpp
import std.compat;
import skl.mwrap.ljson;

int main() {
    // DOM mode 1. The buffer must be writable (reuse mode rewrites it).
    char text[] = R"({"name":"LJSON","ids":[1,2,3]})";
    json_object* root = json_parse_str(text, strlen(text));
    if (!root) return 1;

    json_object* ids = json_get_object_item(root, "ids", nullptr);
    json_items_t items{};
    if (json_get_items(ids, &items) == 0) {
        for (size_t i = 0; i < items.count; ++i)
            std::println("{}", json_get_lint_value(items.items[i].json));
        json_free_items(&items);
    }

    size_t length = 0;
    char* out = json_print_unformat(root, json_item_total_get(root), &length, nullptr);
    std::println("{}", out);
    json_memory_free(out);
    json_del_object(root);
}
```

The C parse APIs take a writable `char*`, never a string literal: reuse mode (mode 3) rewrites the buffer in place so strings point into it.

## Choosing a mode

- Parse: mode 1 `json_parse_str`, mode 2 `json_fast_parse_str(mem)`, mode 3 `json_reuse_parse_str(mem)` (fastest, rewrites the buffer), mode 4 `json_parse_file`, mode 5 `json_fast_parse_file(mem)`, mode 6 `json_sax_parse_str`, mode 7 `json_sax_parse_file`.
- Print: DOM `json_print_format` / `json_print_unformat`, or streaming to a file with `json_fprint_format` / `json_fprint_unformat`; SAX with `json_sax_print_*_start(..., ptr)`, `json_sax_print_*` and `json_sax_print_finish`.
- A pool (`json_mem_t` from `pjson_memory_init`) has no per-node delete: call `pjson_memory_free`, and `pjson_memory_refresh` between reuse iterations.
- The file print functions return the literal `"ok"`, not an allocated string.
- `json_sax_print_array_null` / `json_sax_print_object_null` are corrected to call the two-argument `json_sax_print_null`; the upstream macros pass three arguments and do not compile.
- LJSON 5.0.6 can abort on some malformed inputs in its parse-error path (for example an unquoted key with `json5-special-quotes` off). Validate untrusted input, or enable `json5-full` when those JSON5 forms are intended.

## Macros and headers

Object-like macros are global constants of the same name: `JSON_VERSION`, `JSON_SAX_APIS_SUPPORT`. Use them directly after importing `skl.mwrap.ljson` or `skl.mwrap.ljson.macros`.

Do not include `json.h` or `jnum.h` together with the module when using the adapted names: the header defines C-linkage `static inline` functions, while the module exports C++-linkage global functions with the same names, and the compiler rejects the conflict. Import the module and call the global names instead; the headers are not needed beside it.

## Features

| Feature                | Effect                                                             |
| ---------------------- | ------------------------------------------------------------------ |
| `json5-comments`       | accept C-style comments (`JSON_PARSE_SKIP_COMMENT=1`)              |
| `json5-special-quotes` | accept single-quoted/unquoted keys (`JSON_PARSE_SPECIAL_QUOTES=1`) |
| `json5-full`           | both of the above                                                  |
| `empty-key`            | accept empty-string keys                                           |
| `small-lut`            | smaller lookup table in the number engine                          |
| `error-print`          | print parse errors to stderr                                       |
