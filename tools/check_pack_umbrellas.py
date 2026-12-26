#!/usr/bin/env python3
"""Gate L: pack convenience umbrellas U_<packId>.h (docs/includes.md)."""

from __future__ import annotations

import os
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
PACKS = ROOT / "packs"

MCU_PACKS = {"rigEspnow", "rigNet", "rigDmx", "rigSacn"}
SKIP_NAMES = {"uxplay_embed_api.h"}
INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"')
U_INCLUDE_RE = re.compile(r'^\s*#\s*include\s+[<"]U_[^>"]+[>"]')

SKIP_DIR_PARTS = {"third_party", "build", "examples", "_deps", ".git"}


def is_skipped_path(path: pathlib.Path) -> bool:
    return any(part in SKIP_DIR_PARTS for part in path.parts)


def iter_files(root: pathlib.Path, suffixes: set[str]):
    if not root.is_dir():
        return
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in SKIP_DIR_PARTS]
        for name in filenames:
            path = pathlib.Path(dirpath) / name
            if path.suffix.lower() in suffixes:
                yield path


def pack_header_root(pack_dir: pathlib.Path) -> pathlib.Path | None:
    src = pack_dir / "src"
    if src.is_dir():
        return src
    if pack_dir.name == "rigBlend2D" and (pack_dir / "rigBlend2D.h").is_file():
        return pack_dir
    return None


def umbrella_path(pack_dir: pathlib.Path, header_root: pathlib.Path) -> pathlib.Path:
    return header_root / f"U_{pack_dir.name}.h"


def is_internal(name: str) -> bool:
    return name.endswith("Internal.h")


def public_headers(pack_dir: pathlib.Path, header_root: pathlib.Path) -> list[str]:
    pack_id = pack_dir.name
    umbrella_name = f"U_{pack_id}.h"
    found: list[str] = []
    for path in iter_files(header_root, {".h"}):
        if pack_id == "rigBlend2D" and "third_party" in path.parts:
            continue
        if path.name == umbrella_name:
            continue
        if is_internal(path.name) or path.name in SKIP_NAMES:
            continue
        if pack_id in MCU_PACKS and path.name == f"{pack_id}.h":
            continue
        rel = path.relative_to(header_root).as_posix()
        found.append(rel)
    found.sort()
    return found


def umbrella_includes(path: pathlib.Path) -> list[str]:
    includes: list[str] = []
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        match = INCLUDE_RE.match(line)
        if match:
            includes.append(match.group(1).replace("\\", "/"))
    return includes


def pack_sources(pack_dir: pathlib.Path) -> list[pathlib.Path]:
    sources: list[pathlib.Path] = []
    roots = []
    src = pack_dir / "src"
    if src.is_dir():
        roots.append(src)
    if pack_dir.name == "rigBlend2D":
        roots.append(pack_dir)
        windows = pack_dir / "windows"
        if windows.is_dir():
            roots.append(windows)
    seen: set[pathlib.Path] = set()
    suffixes = {".h", ".hpp", ".cpp", ".c", ".cc"}
    for root in roots:
        if not root.is_dir():
            continue
        for path in iter_files(root, suffixes):
            if path in seen:
                continue
            seen.add(path)
            sources.append(path)
    return sources


def main() -> int:
    if not PACKS.is_dir():
        return 0

    hits: list[str] = []
    for pack_dir in sorted(p for p in PACKS.iterdir() if p.is_dir()):
        header_root = pack_header_root(pack_dir)
        if header_root is None:
            continue
        public = public_headers(pack_dir, header_root)
        if not public:
            continue

        umbrella = umbrella_path(pack_dir, header_root)
        rel_umbrella = umbrella.relative_to(ROOT).as_posix()
        if not umbrella.is_file():
            hits.append(f"{rel_umbrella}: missing pack convenience umbrella")
            continue

        includes = umbrella_includes(umbrella)
        include_set = set(includes)
        public_set = set(public)

        for header in public:
            if header not in include_set and pathlib.Path(header).name not in include_set:
                hits.append(f"{rel_umbrella}: missing #include \"{header}\"")

        for inc in includes:
            name = pathlib.Path(inc).name
            if name.endswith("Internal.h"):
                hits.append(f"{rel_umbrella}: includes internal header {inc}")
            if inc.startswith("U_") or name.startswith("U_"):
                hits.append(f"{rel_umbrella}: includes another umbrella {inc}")
            # Foreign pack headers live on other include paths. This pack's
            # public set is the only allowed quoted includes.
            if inc not in public_set and name not in {pathlib.Path(h).name for h in public}:
                hits.append(f"{rel_umbrella}: includes header not in this pack's public surface: {inc}")

        for src in pack_sources(pack_dir):
            if src.resolve() == umbrella.resolve():
                continue
            text = src.read_text(encoding="utf-8", errors="replace")
            for i, line in enumerate(text.splitlines(), 1):
                if U_INCLUDE_RE.match(line):
                    rel = src.relative_to(ROOT).as_posix()
                    hits.append(f"{rel}:{i}: pack source includes an umbrella header")

    for hit in hits:
        print(hit)
    return 1 if hits else 0


if __name__ == "__main__":
    sys.exit(main())
