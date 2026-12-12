#!/usr/bin/env python3
"""Check the package records: one version, upstream provenance, licenses.

Run from the repository root:

    python3 tools/check_release.py
"""

from __future__ import annotations

import hashlib
import re
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PACKAGE = "sukanle.mwrap.ljson"
UPSTREAM = ROOT / "upstream" / "ljson"


def fail(message: str) -> None:
    print(f"error: {message}", file=sys.stderr)
    raise SystemExit(1)


def main() -> int:
    manifest = tomllib.loads((ROOT / "mcpp.toml").read_text())
    package = manifest["package"]
    metadata = package.get("metadata", {}).get("mwrap", {})
    upstream = tomllib.loads((UPSTREAM / "upstream.toml").read_text())

    version = package["version"]
    if not re.fullmatch(r"\d+\.\d+\.\d+(\.\d+)?", version):
        fail(f"package version {version!r} is not upstream[.revision]")
    if metadata.get("upstream-version") != upstream["version"]:
        fail("mcpp.toml and upstream.toml disagree on the upstream version")
    if not version.startswith(upstream["version"]):
        fail(f"package version {version} does not name upstream {upstream['version']}")
    if package["license"] != "Apache-2.0":
        fail("the wrapper license is Apache-2.0")

    for required in ("LICENSE", "NOTICE", "README.md", "README.zh.md", "docs/skill.md",
                     "src/ljson.cppm", "src/inline.cpp", "src/macros.cppm"):
        if not (ROOT / required).is_file():
            fail(f"missing {required}")

    if package.get("agent_skill_doc") != "docs/skill.md":
        fail("agent_skill_doc must name docs/skill.md")
    if package.get("namespace") != "sukanle.mwrap" or package.get("name") != "ljson":
        fail(f"package identity is not {PACKAGE}")
    if "mcpplibs" in package.get("repo", ""):
        fail("a personal wrapper cannot claim a mcpplibs repository")

    for header in ("json.h", "jnum.h"):
        vendored = (UPSTREAM / "src" / header).read_bytes()
        public = (ROOT / "include" / "ljson" / header).read_bytes()
        if vendored != public:
            fail(f"include/ljson/{header} differs from the vendored upstream header")

    for entry in upstream.get("file", []) + upstream.get("document", []):
        path = UPSTREAM / entry["path"]
        if not path.is_file():
            fail(f"upstream record names a missing file: {entry['path']}")
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if digest != entry["sha256"]:
            fail(f"{entry['path']} does not match its recorded sha256")

    for language in ("README.md", "README.zh.md"):
        text = (ROOT / language).read_text()
        for needle in (PACKAGE, "5.0.6", "upstream/ljson/"):
            if needle not in text:
                fail(f"{language} does not mention {needle}")

    print(f"records: {PACKAGE} {version} over LJSON {upstream['version']} "
          f"({len(upstream.get('file', []))} source files, {len(upstream.get('document', []))} documents)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
