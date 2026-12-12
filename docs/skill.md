---
name: sukanle.mwrap.ljson
description: LJSON 5.0.6 as a C++23 module - JSON5 parsing/printing (7 parse modes, 4 print modes) and a fast number<->string engine. Use when a project needs to parse or print JSON through import sukanle.mwrap.ljson, to choose the DOM, pool, reuse, file or SAX mode, or to convert numbers with jnum.
---

# sukanle.mwrap.ljson

LJSON parses and prints JSON5 and converts numbers to and from strings. The
implementation is the upstream C99 source compiled by mcpp; this package adds
the C++23 module. Upstream documentation: https://github.com/Sukanle/LJSON

Dependency:

```toml
sukanle.mwrap.ljson = { version = "5.0.6" }
# or before the index entry exists:
sukanle.mwrap.ljson = { git = "https://github.com/Sukanle/LJSON-m.git", tag = "mwrap-5.0.6" }
```

## Names

- `import sukanle.mwrap.ljson;` exports the external API of `json.h` and
  `jnum.h` globally, under the upstream names: `json_object`, `json_items_t`,
  `json_mem_t`, `JSON_*` enumerators, `json_parse_common`,
  `json_get_object_item`, `json_print_common`, `json_sax_print_value`,
  `jnum_parse_num`, ...
- The headers' `static inline` API has internal linkage and cannot be exported
  by name. It lives in namespace `sukanle::mwrap::ljson` with the same names
  and signatures: `json_parse_str`, `json_fast_parse_str`,
  `json_reuse_parse_str`, `json_parse_file`, `json_print_format`,
  `json_print_unformat`, `json_fprint_format`, `json_create_*`, `json_add_*`,
  `json_get_*_value`, `json_set_*`, `json_sax_print_*`, `json_sax_parse_str`,
  `jnum_parse`, `jnum_atoi`, `jnum_dtoa`, ...
- The function-like macros that only alias a function (`json_array_append_null`,
  `json_object_append_object`, `json_sax_print_array_start`, ...) are functions
  of the same name in `sukanle::mwrap::ljson`.
- Object-like macros are constants in `sukanle::mwrap::ljson::macros`:
  `JSON_VERSION` (0x050006), `JSON_SAX_APIS_SUPPORT` (1).

## A program

```cpp
import std;
import sukanle.mwrap.ljson;

namespace ljson = sukanle::mwrap::ljson;

int main() {
    // DOM mode 1. The buffer must be writable (reuse mode rewrites it).
    char text[] = R"({"name":"LJSON","ids":[1,2,3]})";
    json_object* root = ljson::json_parse_str(text, std::strlen(text));
    if (!root) return 1;

    json_object* ids = json_get_object_item(root, "ids", nullptr);
    json_items_t items{};
    if (json_get_items(ids, &items) == 0) {
        for (std::size_t i = 0; i < items.count; ++i)
            std::println("{}", ljson::json_get_lint_value(items.items[i].json));
        json_free_items(&items);
    }

    std::size_t length = 0;
    char* out = ljson::json_print_unformat(root, json_item_total_get(root), &length, nullptr);
    std::println("{}", out);
    json_memory_free(out);
    json_del_object(root);
}
```

## Choosing a mode

- Parse: mode 1 `json_parse_str`, mode 2 `json_fast_parse_str(mem)`, mode 3
  `json_reuse_parse_str(mem)` (fastest, rewrites the buffer), mode 4
  `json_parse_file`, mode 5 `json_fast_parse_file(mem)`, mode 6
  `json_sax_parse_str`, mode 7 `json_sax_parse_file`.
- Print: DOM `json_print_format` / `json_print_unformat`, or streaming to a file
  with `json_fprint_format` / `json_fprint_unformat`; SAX with
  `json_sax_print_*_start(..., ptr)`, `json_sax_print_*` and
  `json_sax_print_finish`.
- A pool (`json_mem_t` from `pjson_memory_init`) has no per-node delete: call
  `pjson_memory_free`, and `pjson_memory_refresh` between reuse iterations.
- The file print functions return the literal `"ok"`, not an allocated string.
- `json_sax_print_array_null` / `json_sax_print_object_null` are corrected to
  call the two-argument `json_sax_print_null`; the upstream macros pass three
  arguments and do not compile.
- LJSON 5.0.6 can abort on some malformed inputs in its parse-error path (for
  example an unquoted key with `json5-special-quotes` off). Validate untrusted
  input, or enable `json5-full` when those JSON5 forms are intended.

## Macros and headers

An active object-like macro also expands in a qualified name, so `JSON_VERSION`
from `json.h` is not usable as `macros::JSON_VERSION` in the same unit without
capturing or `#undef`ing it first.

A unit that includes `json.h` or `jnum.h` puts every `#include` before the first
`import`. The header's static inline functions and macros then work beside the
module's namespace API.

## Features

| Feature | Effect |
|---|---|
| `json5-comments` | accept C-style comments (`JSON_PARSE_SKIP_COMMENT=1`) |
| `json5-special-quotes` | accept single-quoted/unquoted keys (`JSON_PARSE_SPECIAL_QUOTES=1`) |
| `json5-full` | both of the above |
| `empty-key` | accept empty-string keys |
| `small-lut` | smaller lookup table in the number engine |
| `error-print` | print parse errors to stderr |
