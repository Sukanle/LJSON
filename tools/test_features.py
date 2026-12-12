#!/usr/bin/env python3
"""Build and run a small consumer for each LJSON feature.

`mcpp test` runs the package's tests with the default feature set.  This script
creates a throwaway project per feature, depends on this repository by path,
and checks the switch really reaches the vendored json.c:

    python3 tools/test_features.py [--toolchain <spec>]
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

PROGRAM = """\
import sukanle.mwrap.ljson;

#include <cstdio>
#include <cstring>

namespace ljson = sukanle::mwrap::ljson;

int main() {{
    char comment[] = R"({{"a":/* comment */1}})";
    // A value in single quotes: it fails cleanly while the switch is off.
    char quoted[] = R"({{"b": 'x'}})";

    json_object* with_comment = ljson::json_parse_str(comment, std::strlen(comment));
    json_object* with_quote = ljson::json_parse_str(quoted, std::strlen(quoted));

#if {comments_on}
    if (!with_comment || ljson::json_get_int_value(
            json_get_object_item(with_comment, "a", nullptr)) != 1) {{
        std::puts("comment: not accepted");
        return 1;
    }}
#else
    if (with_comment) {{
        std::puts("comment: accepted without the feature");
        return 1;
    }}
#endif
#if {quotes_on}
    json_object* quoted_value = with_quote
        ? json_get_object_item(with_quote, "b", nullptr) : nullptr;
    if (!quoted_value || quoted_value->ikey.type != JSON_STRING ||
        std::strcmp(quoted_value->value.vstr, "x") != 0) {{
        std::puts("single quote: not accepted");
        return 2;
    }}
#else
    if (with_quote) {{
        std::puts("single quote: accepted without the feature");
        return 2;
    }}
#endif
    if (with_comment) json_del_object(with_comment);
    if (with_quote) json_del_object(with_quote);

    char buffer[32];
    if (jnum_dtoa(9.9, buffer) != 3 || std::strcmp(buffer, "9.9") != 0) {{
        std::puts("dtoa");
        return 3;
    }}
    std::puts("ok");
    return 0;
}}
"""

# name, features, comments accepted, single quotes accepted
CASES = [
    ("default", [], 0, 0),
    ("json5-full", ["json5-full"], 1, 1),
    ("json5-comments", ["json5-comments"], 1, 0),
    ("json5-special-quotes", ["json5-special-quotes"], 0, 1),
    ("small-lut", ["small-lut"], 0, 0),
    ("empty-key", ["empty-key"], 0, 0),
    ("error-print", ["error-print"], 0, 0),
]


def run_case(name: str, features: list[str], comments_on: int, quotes_on: int,
             toolchain: str | None) -> bool:
    work = Path(tempfile.mkdtemp(prefix=f"ljson-feature-{name}-"))
    try:
        (work / "src").mkdir()
        dependency = f'sukanle.mwrap.ljson = {{ path = "{ROOT.as_posix()}"'
        if features:
            dependency += f', features = {features!r}'.replace("'", '"')
        dependency += " }"
        (work / "mcpp.toml").write_text(
            "[package]\n"
            f'name = "feature-{name}"\n'
            'version = "0.1.0"\n\n'
            f"[targets.feature-{name}]\n"
            'kind = "bin"\n'
            'main = "src/main.cpp"\n\n'
            "[dependencies]\n"
            f"{dependency}\n"
        )
        (work / "src" / "main.cpp").write_text(
            PROGRAM.format(comments_on=comments_on, quotes_on=quotes_on))
        command = ["mcpp", "run", "--cache", "off"]
        if toolchain:
            command += ["--toolchain", toolchain]
        env = dict(os.environ, XLINGS_NON_INTERACTIVE="1")
        result = subprocess.run(command, cwd=work, capture_output=True, text=True, env=env)
        ok = result.returncode == 0 and "ok" in result.stdout
        print(f"{name:22} {'ok' if ok else 'FAIL'}")
        if not ok:
            sys.stderr.write(result.stdout)
            sys.stderr.write(result.stderr)
        return ok
    finally:
        shutil.rmtree(work, ignore_errors=True)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--toolchain", help="mcpp toolchain spec, e.g. llvm@23.1.3")
    args = parser.parse_args()
    results = [run_case(name, features, comments, quotes, args.toolchain)
               for name, features, comments, quotes in CASES]
    return 0 if all(results) else 1


if __name__ == "__main__":
    raise SystemExit(main())
