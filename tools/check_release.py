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
PACKAGE_DIR = ROOT / "packages" / "ljson"
IDENTITY = "skl.ljson"
UPSTREAM = PACKAGE_DIR / "upstream" / "ljson"


def fail(message: str) -> None:
    print(f"error: {message}", file=sys.stderr)
    raise SystemExit(1)


def main() -> int:
    workspace = tomllib.loads((ROOT / "mcpp.toml").read_text()).get("workspace", {})
    if "packages/ljson" not in workspace.get("members", []):
        fail("the workspace does not list packages/ljson")

    manifest = tomllib.loads((PACKAGE_DIR / "mcpp.toml").read_text())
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

    for required in (
        "LICENSE",
        "NOTICE",
        "README.md",
        "docs/skill.md",
        "modules/ljson.cppm",
        "modules/mwrap_ljson.cppm",
        "modules/macros.cppm",
        "src/ljson.cpp",
        "src/mwrap_ljson.cpp",
        "include/ljson/json.h",
        "include/ljson/jnum.h",
        "templates/basic/template.toml",
        "upstream/ljson/upstream.toml",
    ):
        if not (PACKAGE_DIR / required).is_file():
            fail(f"missing packages/ljson/{required}")

    for required in ("README.md", "README.zh.md", "mcpp.toml"):
        if not (ROOT / required).is_file():
            fail(f"missing {required}")

    if package.get("agent_skill_doc") != "docs/skill.md":
        fail("agent_skill_doc must name docs/skill.md")
    if package.get("namespace") != "skl" or package.get("name") != "ljson":
        fail(f"package identity is not {IDENTITY}")
    if "mcpplibs" in package.get("repo", ""):
        fail("a personal wrapper cannot claim a mcpplibs repository")

    # Deployed files live in the package archive, so the package carries its own
    # copies of the repository-level license and notice.
    for name in ("LICENSE", "NOTICE"):
        if (PACKAGE_DIR / name).read_bytes() != (ROOT / name).read_bytes():
            fail(f"packages/ljson/{name} differs from the repository {name}")

    for header in ("json.h", "jnum.h"):
        vendored = (UPSTREAM / "src" / header).read_bytes()
        public = (PACKAGE_DIR / "include" / "ljson" / header).read_bytes()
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
        for needle in (IDENTITY, "5.0.6", "upstream/ljson/"):
            if needle not in text:
                fail(f"{language} does not mention {needle}")

    # The dependency snippet has to name a tag that actually exists. The
    # repository tags releases v<version>, so reject a stale or invented name.
    expected_tag = f"v{version}"
    for doc in (
        ROOT / "README.md",
        ROOT / "README.zh.md",
        PACKAGE_DIR / "README.md",
        PACKAGE_DIR / "docs" / "skill.md",
    ):
        tags = re.findall(r'tag\s*=\s*"([^"]+)"', doc.read_text())
        if not tags:
            fail(f"{doc.relative_to(ROOT)} does not show the git tag")
        for tag in tags:
            if tag != expected_tag:
                fail(f"{doc.relative_to(ROOT)} uses git tag {tag!r}, expected {expected_tag!r}")

    print(
        f"records: {IDENTITY} {version} over LJSON {upstream['version']} "
        f"({len(upstream.get('file', []))} source files, {len(upstream.get('document', []))} documents)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
