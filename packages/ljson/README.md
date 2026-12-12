# skl.ljson

LJSON 5.0.6 with a C++23 API: the JSON5 parser/printer (seven parse modes, four print modes) and the `jnum` number↔string engine, with the upstream C implementation vendored under [`upstream/ljson/`](upstream/ljson/).

This is the `packages/ljson` member of the LJSON mcpp workspace. The package exports two layers:

- `import skl.ljson;` — RAII/STL C++ API: `Document`, `Value`, `Pool`, SAX events and the `jnum` helpers; it re-exports the C interface below.
- `import skl.mwrap.ljson;` — the raw C interface alone, with the upstream names.
- `import skl.mwrap.ljson.macros;` — `JSON_VERSION` and `JSON_SAX_APIS_SUPPORT`.

```toml
[dependencies]
skl.ljson = { git = "https://github.com/Sukanle/LJSON.git", tag = "mwrap-5.0.6" }
```

```cpp
import std.compat;
import skl.ljson;

using namespace skl::ljson;

int main() {
    auto document = Document::parse(R"({"name":"LJSON","ids":[1,2,3]})");
    if (!document) return 1;

    Value root = document->root();
    std::println("{} {}", root["name"].as_string().value_or("?"),
                 root["ids"][1].as_int().value_or(0));

    auto printed = document->to_string(false);
    std::println("{}", printed.value_or("(print failed)"));
}
```

Or use the C interface directly:

```cpp
import std.compat;
import skl.mwrap.ljson;

int main() {
    char text[] = R"({"name":"LJSON"})";
    json_object* root = json_parse_str(text, strlen(text));
    if (!root) return 1;
    json_del_object(root);
}
```

- C++ interface: [`modules/ljson.cppm`](modules/ljson.cppm) and [`src/ljson.cpp`](src/ljson.cpp). Parsing returns `ParseResult<T>` (`std::expected<T, ParseError>`), with `ParseErrorKind::InvalidJson`/`IoError` now and `offset`/`message` reserved for richer C diagnostics.
- C interface: [`modules/mwrap_ljson.cppm`](modules/mwrap_ljson.cppm) and [`src/mwrap_ljson.cpp`](src/mwrap_ljson.cpp); the object-like macro constants are in [`modules/macros.cppm`](modules/macros.cppm).
- The author's usage sheet, including modes and features, is [`docs/skill.md`](docs/skill.md).
- Public headers: [`include/ljson/`](include/ljson/).
- Tests: `mcpp test` from the repository root.
- Wrapper license: Apache-2.0; upstream LJSON is MIT. Both are deployed beside programs built with the package.

Repository: <https://github.com/Sukanle/LJSON> · Upstream: <https://github.com/Sukanle/LJSON>
