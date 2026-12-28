#!/usr/bin/env python3
"""Render packages/ljson/templates/basic into a temporary project and run it.

The published template depends on the package by version; this checker rewrites
that one line to a path dependency so it can run before a release exists.
"""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PACKAGE = ROOT / "packages" / "ljson"
TEMPLATE = PACKAGE / "templates" / "basic"
NAME = "ljson-template"
VERSION = tomllib.loads((PACKAGE / "mcpp.toml").read_text())["package"]["version"]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--toolchain", help="mcpp toolchain spec, e.g. llvm@23.1.3")
    args = parser.parse_args()

    work = Path(tempfile.mkdtemp(prefix="ljson-template-"))
    try:
        (work / "src").mkdir()
        manifest = (TEMPLATE / "mcpp.toml.in").read_text()
        manifest = (
            manifest.replace("{{project.name}}", NAME)
            .replace("{{self.name}}", "skl.ljson")
            .replace("{{self.version}}", VERSION)
        )
        manifest = manifest.replace(f'skl.ljson = "{VERSION}"', f'skl.ljson = {{ path = "{PACKAGE.as_posix()}" }}')
        (work / "mcpp.toml").write_text(manifest)
        program = (TEMPLATE / "src" / "main.cpp.in").read_text().replace("{{project.name}}", NAME)
        (work / "src" / "main.cpp").write_text(program)

        command = ["mcpp", "run"]
        if args.toolchain:
            command += ["--toolchain", args.toolchain]
        result = subprocess.run(
            command, cwd=work, capture_output=True, text=True, env=dict(os.environ, XLINGS_NON_INTERACTIVE="1")
        )
        expected = [f"LJSON {VERSION} (mask 0xcafe)", "tag 2: streaming", f'{{"name":"LJSON","version":"{VERSION}"']
        ok = result.returncode == 0 and all(text in result.stdout for text in expected)
        print(f"template/basic {'ok' if ok else 'FAIL'}")
        if not ok:
            sys.stderr.write(result.stdout)
            sys.stderr.write(result.stderr)
        return 0 if ok else 1
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    raise SystemExit(main())
