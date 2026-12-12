#!/usr/bin/env python3
"""Generate the LJSON module units from the upstream headers.

The public surface of json.h and jnum.h is read from Clang's AST, so an
upstream change is never silently missed:

  * types and enumerators of the headers are re-exported under their names;
  * functions with external linkage are re-exported under their names;
  * the `static inline` functions have internal linkage and cannot be
    exported name.  Each is adapted as a global function of the same name and
    signature, calling upstream's own body (packages/ljson/src/mwrap_ljson.cpp);
  * the object-like macros of the headers become global constants in
    skl.mwrap.ljson.macros.

Run from the repository root:

    python3 tools/gen_exports.py          # write packages/ljson/modules/*.cppm
                                          # and packages/ljson/src/mwrap_ljson.cpp
    python3 tools/gen_exports.py --check  # fail if the generated files are stale
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PACKAGE = ROOT / "packages" / "ljson"
UPSTREAM = PACKAGE / "upstream" / "ljson" / "src"
MODULES = PACKAGE / "modules"
SRC = PACKAGE / "src"
HEADERS = ("json.h", "jnum.h")
VERSION = tomllib.loads((PACKAGE / "mcpp.toml").read_text())["package"]["version"]

# Function-like macros of the headers that stay macros in C++ and only alias a
# function.  They are adapted next to the `static inline` functions so that a
# module user calls them by name too.  (return type, [(parameter type, name)],
# callee, [arguments]).
ALIASES = [
    ("json_object *", "json_array_append_null", [("json_object *", "array")], "json_add_null_to_array", ["array"]),
    ("json_object *", "json_array_append_array", [("json_object *", "array")], "json_add_array_to_array", ["array"]),
    ("json_object *", "json_array_append_object", [("json_object *", "array")], "json_add_object_to_array", ["array"]),
    (
        "json_object *",
        "json_object_append_null",
        [("json_object *", "object"), ("json_string_t *", "jkey")],
        "json_add_null_to_object",
        ["object", "jkey"],
    ),
    (
        "json_object *",
        "json_object_append_array",
        [("json_object *", "object"), ("json_string_t *", "jkey")],
        "json_add_array_to_object",
        ["object", "jkey"],
    ),
    (
        "json_object *",
        "json_object_append_object",
        [("json_object *", "object"), ("json_string_t *", "jkey")],
        "json_add_object_to_object",
        ["object", "jkey"],
    ),
    (
        "json_object *",
        "pjson_array_append_null",
        [("json_object *", "array"), ("json_mem_t *", "mem")],
        "pjson_add_null_to_array",
        ["array", "mem"],
    ),
    (
        "json_object *",
        "pjson_array_append_array",
        [("json_object *", "array"), ("json_mem_t *", "mem")],
        "pjson_add_array_to_array",
        ["array", "mem"],
    ),
    (
        "json_object *",
        "pjson_array_append_object",
        [("json_object *", "array"), ("json_mem_t *", "mem")],
        "pjson_add_object_to_array",
        ["array", "mem"],
    ),
    (
        "json_object *",
        "pjson_object_append_null",
        [("json_object *", "object"), ("json_string_t *", "jkey"), ("json_mem_t *", "mem")],
        "pjson_add_null_to_object",
        ["object", "jkey", "mem"],
    ),
    (
        "json_object *",
        "pjson_object_append_array",
        [("json_object *", "object"), ("json_string_t *", "jkey"), ("json_mem_t *", "mem")],
        "pjson_add_array_to_object",
        ["object", "jkey", "mem"],
    ),
    (
        "json_object *",
        "pjson_object_append_object",
        [("json_object *", "object"), ("json_string_t *", "jkey"), ("json_mem_t *", "mem")],
        "pjson_add_object_to_object",
        ["object", "jkey", "mem"],
    ),
    # Upstream's json_sax_print_array_null passes three arguments to a two
    # argument json_sax_print_null; the adaptation passes the key only.
    ("int", "json_sax_print_array_null", [("json_sax_print_hd", "handle")], "json_sax_print_null", ["handle", "NULL"]),
    (
        "int",
        "json_sax_print_array_start",
        [("json_sax_print_hd", "handle"), ("json_string_t *", "jkey")],
        "json_sax_print_array",
        ["handle", "jkey", "JSON_SAX_START"],
    ),
    (
        "int",
        "json_sax_print_array_finish",
        [("json_sax_print_hd", "handle")],
        "json_sax_print_array",
        ["handle", "NULL", "JSON_SAX_FINISH"],
    ),
    (
        "int",
        "json_sax_print_object_null",
        [("json_sax_print_hd", "handle"), ("json_string_t *", "jkey")],
        "json_sax_print_null",
        ["handle", "jkey"],
    ),
    (
        "int",
        "json_sax_print_object_start",
        [("json_sax_print_hd", "handle"), ("json_string_t *", "jkey")],
        "json_sax_print_object",
        ["handle", "jkey", "JSON_SAX_START"],
    ),
    (
        "int",
        "json_sax_print_object_finish",
        [("json_sax_print_hd", "handle")],
        "json_sax_print_object",
        ["handle", "NULL", "JSON_SAX_FINISH"],
    ),
]


def clangxx() -> str:
    for candidate in (os.environ.get("CXX"), "clang++"):
        if candidate and shutil.which(candidate):
            return candidate
    sys.exit("error: clang++ is required to read the headers (set CXX)")


def ast_dump(header: str, workdir: Path) -> list[dict]:
    tu = workdir / f"tu_{Path(header).stem}.cpp"
    tu.write_text(f'#include "{header}"\n')
    proc = subprocess.run(
        [clangxx(), "-std=c++23", f"-I{UPSTREAM}", "-Xclang", "-ast-dump=json", "-fsyntax-only", str(tu)],
        capture_output=True,
        text=True,
    )
    if proc.returncode != 0:
        sys.stderr.write(proc.stderr)
        sys.exit(f"error: clang++ could not parse {header}")
    return json.loads(proc.stdout)


def walk(node) -> list[dict]:
    nodes: list[dict] = []
    stack = [node]
    while stack:
        current = stack.pop()
        if isinstance(current, dict):
            nodes.append(current)
            stack.extend(reversed(current.get("inner", [])))
        elif isinstance(current, list):
            stack.extend(reversed(current))
    return nodes


def locations(node: dict):
    """The locations to attribute a declaration: its own and, for a
    macro expansion, the spelling and expansion locations."""
    loc = node.get("loc", {})
    if loc:
        yield loc
    for key in ("spellingLoc", "expansionLoc"):
        if key in loc:
            yield loc[key]
    for key in ("spellingLoc", "expansionLoc"):
        if key in node:
            yield node[key]


def belongs(node: dict, tu_name: str, header: str) -> bool:
    for loc in locations(node):
        if Path(loc.get("file", "")).name == header:
            return True
        if not loc.get("file") and Path(loc.get("includedFrom", {}).get("file", "")).name == tu_name:
            return True
    return False


def return_type(node: dict) -> str:
    return node["type"]["qualType"].split("(", 1)[0].strip()


def declare(type_name: str, name: str) -> str:
    if type_name.endswith("*"):
        return f"{type_name}{name}"
    return f"{type_name} {name}"


RENAMED_PREFIX = "skl_ljson_header_"

# jnum.h declares these as external functions under _MSC_VER and as static
# inline functions elsewhere.  A renamed declaration under MSVC would refer to
# a definition that does not exist, so only the inline form is renamed and
# wrapped; on MSVC the header's external declaration is exported directly.
MSVC_EXTERNAL = {"jnum_atoi", "jnum_atol", "jnum_atoh", "jnum_atolh", "jnum_atod"}


def is_msvc_external(name: str) -> bool:
    return name in MSVC_EXTERNAL


def rename_macros(inline) -> list[str]:
    """Rename the headers' static inline functions while they are included."""
    normal: list[str] = []
    conditional: list[str] = []
    seen = set()
    for node in inline:
        name = node["name"]
        if name in seen:
            continue
        seen.add(name)
        target = conditional if is_msvc_external(name) else normal
        target.append(f"#define {name} {RENAMED_PREFIX}{name}")
    out = normal
    if conditional:
        out += ["#if !defined(_MSC_VER)"] + conditional + ["#endif"]
    return out


def unrename_macros(inline, aliases) -> list[str]:
    out = []
    seen = set()
    for node in inline:
        name = node["name"]
        if name in seen:
            continue
        seen.add(name)
        out.append(f"#undef {name}")
    out += [f"#undef {name}" for _, name, _, _, _ in aliases]
    return out


def parameter_decl(decl: dict) -> str:
    name = decl.get("name") or "_arg"
    type_name = decl["type"]["qualType"]
    if "(*)" in type_name:
        return type_name.replace("(*)", f"(*{name})", 1)
    if "[" in type_name:
        return type_name.replace("[", f" {name}[", 1)
    return declare(type_name, name)


def function_parts(node: dict):
    params = [c for c in node.get("inner", []) if c.get("kind") == "ParmVarDecl"]
    decls = [parameter_decl(p) for p in params]
    args = [p.get("name") or f"_arg{i}" for i, p in enumerate(params)]
    return return_type(node), decls, args


def pointer_type(ret: str, param_types: list[str]) -> str:
    return f"{ret} (*)({', '.join(param_types)})"


def param_types(node: dict) -> list[str]:
    return [p["type"]["qualType"] for p in node.get("inner", []) if p.get("kind") == "ParmVarDecl"]


def collect(header: str, workdir: Path):
    tu_name = f"tu_{Path(header).stem}.cpp"
    nodes = walk(ast_dump(header, workdir))
    types: list[str] = []
    enumerators: list[str] = []
    external: list[dict] = []
    inline: list[dict] = []
    seen_types: set[str] = set()

    for node in nodes:
        if not belongs(node, tu_name, header) or node.get("isImplicit"):
            continue
        kind = node.get("kind")
        name = node.get("name")
        if kind in ("TypedefDecl", "CXXRecordDecl") and name and name not in seen_types:
            # A record already named by its typedef is exported once.
            if kind == "CXXRecordDecl" and not node.get("completeDefinition"):
                continue
            seen_types.add(name)
            types.append(name)
        elif kind == "EnumConstantDecl" and name:
            enumerators.append(name)
        elif kind == "FunctionDecl" and name and not name.startswith("__"):
            if node.get("storageClass") == "static":
                inline.append(node)
            else:
                external.append(node)
    return types, enumerators, external, inline


def macros() -> list[tuple[str, int]]:
    tu = tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False)
    tu.write('#include "json.h"\n#include "jnum.h"\n')
    tu.close()
    proc = subprocess.run(
        [clangxx(), "-std=c++23", f"-I{UPSTREAM}", "-E", "-dM", tu.name],
        capture_output=True,
        text=True,
    )
    os.unlink(tu.name)
    if proc.returncode != 0:
        sys.exit("error: clang++ could not list the macros")
    found: list[tuple[str, int]] = []
    for line in proc.stdout.splitlines():
        match = re.match(r"#define (JSON_[A-Z0-9_]+) (-?(?:0x[0-9a-fA-F]+|\d+))$", line)
        if match:
            found.append((match.group(1), int(match.group(2), 0)))
    return sorted(found)


def module_text(types, enumerators, external, inline) -> str:
    out = [
        f"// Generated by tools/gen_exports.py from LJSON {VERSION}'s json.h and jnum.h --",
        "// do not edit by hand.",
        "//",
        "// skl.mwrap.ljson -- the C interface of LJSON, the JSON5",
        "// parser/printer and number<->string engine.  The C++ API is skl.ljson.",
        "// Every exported global keeps its upstream name; importing this module is",
        "// enough to call json_parse_str, jnum_dtoa, ... directly.",
        "// The static inline API (internal linkage, not exportable) is adapted as",
        "// global functions, each calling upstream's own inline body",
        "// (src/mwrap_ljson.cpp).  The object-like macros are in",
        "// skl.mwrap.ljson.macros, re-exported here.",
        "module;",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "#include <stdbool.h>",
        "#include <string.h>",
        "",
    ]
    out += rename_macros(inline)
    out += ['#include "json.h"', '#include "jnum.h"', ""]
    out += unrename_macros(inline, ALIASES)
    out += ["", "// the static inline API, adapted as global functions"]
    for node in inline:
        ret, params, _ = function_parts(node)
        guard = is_msvc_external(node["name"])
        if guard:
            out.append("#if !defined(_MSC_VER)")
        out.append(f"{declare(ret, node['name'])}({', '.join(params)});")
        if guard:
            out.append("#endif")
    out += ["", "// the function-like macros that only alias a function, as functions"]
    for ret, name, params, _, _ in ALIASES:
        out.append(f"{declare(ret, name)}({', '.join(declare(t, n) for t, n in params)});")
    out += [
        "",
        "export module skl.mwrap.ljson;",
        "",
        "export import skl.mwrap.ljson.macros;",
        "",
        f"// types ({len(types)})",
    ]
    out += [f"export using ::{name};" for name in types]
    out += ["", f"// enumerators ({len(enumerators)})"]
    out += [f"export using ::{name};" for name in enumerators]
    out += ["", f"// functions of external linkage ({len(external)})"]
    for node in external:
        out.append(f"export using ::{node['name']};")
    out += ["", f"// adapted static inline functions ({len(inline)} + aliases), now global"]
    for node in inline:
        out.append(f"export using ::{node['name']};")
    for _, name, _, _, _ in ALIASES:
        out.append(f"export using ::{name};")
    out.append("")
    return "\n".join(out)


def inline_text(inline) -> str:
    out = [
        f"// Generated by tools/gen_exports.py from LJSON {VERSION}'s json.h and jnum.h --",
        "// do not edit by hand.",
        "//",
        "// The adaptations of the static inline API: each calls upstream's own inline",
        "// body, which is visible in this translation unit only.  The header's inline",
        "// names are renamed while it is included so this file can define the same",
        "// names globally for the module to export.",
        "module;",
        "#include <stddef.h>",
        "#include <stdint.h>",
        "#include <stdbool.h>",
        "#include <string.h>",
        "",
    ]
    out += rename_macros(inline)
    out += ['#include "json.h"', '#include "jnum.h"', ""]
    out += unrename_macros(inline, ALIASES)
    out.append("")
    for node in inline:
        ret, params, args = function_parts(node)
        call = f"{RENAMED_PREFIX}{node['name']}({', '.join(args)})"
        decl = f"{declare(ret, node['name'])}({', '.join(params)})"
        guard = is_msvc_external(node["name"])
        if guard:
            out.append("#if !defined(_MSC_VER)")
        if ret == "void":
            out.append(f"{decl} {{ {call}; }}")
        else:
            out.append(f"{decl} {{ return {call}; }}")
        if guard:
            out.append("#endif")
    out += ["", "// the function-like macros that only alias a function, as functions"]
    for ret, name, params, callee, args in ALIASES:
        signature = ", ".join(declare(t, n) for t, n in params)
        call = f"{RENAMED_PREFIX}{callee}({', '.join(args)})"
        decl = f"{declare(ret, name)}({signature})"
        if ret == "void":
            out.append(f"{decl} {{ {call}; }}")
        else:
            out.append(f"{decl} {{ return {call}; }}")
    out += ["", "module skl.mwrap.ljson;", ""]
    return "\n".join(out)


def macros_text(constants) -> str:
    out = [
        f"// Generated by tools/gen_exports.py from LJSON {VERSION}'s json.h -- do not edit",
        "// by hand.",
        "//",
        "// The object-like macros of json.h as global constants of the same name",
        "// (a named module cannot export a macro).",
        "module;",
        '#include "json.h"',
        "",
        "namespace skl_ljson_capture {",
    ]
    for name, value in constants:
        out.append(f"inline constexpr int value_{name} = {name};")
    out.append("}  // namespace skl_ljson_capture")
    out.append("")
    for name, _ in constants:
        out.append(f"#undef {name}")
    out += [
        "",
        "export module skl.mwrap.ljson.macros;",
        "",
    ]
    for name, _ in constants:
        out.append(f"export inline constexpr int {name} = skl_ljson_capture::value_{name};")
    out.append("")
    return "\n".join(out)


def link_test_text(external, inline) -> str:
    out = [
        f"// Generated by tools/gen_exports.py from LJSON {VERSION}'s json.h and jnum.h --",
        "// do not edit by hand.",
        "//",
        "// Every exported and every adapted function is referenced through a typed",
        "// function pointer, so a declaration the implementation does not define fails",
        "// at link time.  The overloaded names are disambiguated by the cast.",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "import skl.mwrap.ljson;",
        "",
        "int main() {",
    ]
    for node in external:
        ret = return_type(node)
        types = param_types(node)
        out.append(f"    (void)static_cast<{pointer_type(ret, types)}>(&::{node['name']});")
    for node in inline:
        ret = return_type(node)
        types = param_types(node)
        out.append(f"    (void)static_cast<{pointer_type(ret, types)}>(&::{node['name']});")
    for ret, name, params, _, _ in ALIASES:
        types = [t for t, _ in params]
        out.append(f"    (void)static_cast<{pointer_type(ret, types)}>(&::{name});")
    out += ["    return 0;", "}", ""]
    return "\n".join(out)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check", action="store_true", help="fail if the committed units differ from the generated ones"
    )
    args = parser.parse_args()

    with tempfile.TemporaryDirectory() as tmp:
        workdir = Path(tmp)
        types, enumerators, external, inline = [], [], [], []
        for header in HEADERS:
            t, e, x, i = collect(header, workdir)
            types += t
            enumerators += e
            external += x
            inline += i

    files = {
        MODULES / "mwrap_ljson.cppm": module_text(types, enumerators, external, inline),
        SRC / "mwrap_ljson.cpp": inline_text(inline),
        MODULES / "macros.cppm": macros_text(macros()),
        PACKAGE / "tests" / "surface_link_test.cpp": link_test_text(external, inline),
    }

    if args.check:
        stale = []
        for path, text in files.items():
            current = path.read_text() if path.exists() else ""
            if current != text:
                stale.append(path)
        if stale:
            for path in stale:
                print(f"stale: {path.relative_to(ROOT)}", file=sys.stderr)
            print("run python3 tools/gen_exports.py", file=sys.stderr)
            return 1
        print(
            f"surface: {len(types)} types, {len(enumerators)} enumerators, "
            f"{len(external)} functions, {len(inline)} static inline functions, "
            f"{len(ALIASES)} macro aliases"
        )
        return 0

    for path, text in files.items():
        path.write_text(text)
        print(f"wrote {path.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
