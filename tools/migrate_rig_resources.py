#!/usr/bin/env python3
"""Upgrade legacy plotter .rig JSON keys offline:
  - x.rigkit.resource_library -> x.rigkit.document_assets
  - x.rigkit.plot_doc         -> x.rigkit.vector_doc
  - x.rigkit.plot_doc_ref     -> x.rigkit.vector_doc_ref

Converts plotter-only CResource rows (svg/dxf/gcode/obj/image) into
CAssetRef kinds (document/model/image/other) plus a display name, and renames
pre-refactor plot_doc / plot_doc_ref keys. No runtime C++ shim - run this
offline on existing project files.

Usage:
  python tools/migrate_rig_resources.py path/to/file.rig
  python tools/migrate_rig_resources.py path/to/dir --recursive
  python tools/migrate_rig_resources.py path/to/file.rig --dry-run
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path
from typing import Any

OLD_SCHEMA = "x.rigkit.resource_library"
NEW_SCHEMA = "x.rigkit.document_assets"

KEY_RENAMES = (
	("x.rigkit.plot_doc", "x.rigkit.vector_doc"),
	("x.rigkit.plot_doc_ref", "x.rigkit.vector_doc_ref"),
)

KIND_MAP = {
	"svg": "document",
	"dxf": "document",
	"gcode": "document",
	"obj": "model",
	"image": "image",
	"snippet": None,  # skipped historically
}


def map_kind(old: str) -> str | None:
	key = (old or "svg").strip().lower()
	if key in KIND_MAP:
		return KIND_MAP[key]
	return "other"


def convert_entries(entries: list[Any]) -> list[dict[str, Any]]:
	out: list[dict[str, Any]] = []
	for row in entries:
		if not isinstance(row, dict):
			continue
		kind = map_kind(str(row.get("kind", "svg")))
		if kind is None:
			continue
		new_row: dict[str, Any] = {
			"kind": kind,
			"path": row.get("path", "") or "",
		}
		name = row.get("name", "") or ""
		if name:
			new_row["name"] = name
		out.append(new_row)
	return out


def migrate_components(components: dict[str, Any]) -> int:
	changes = 0
	if OLD_SCHEMA in components:
		old = components.pop(OLD_SCHEMA)
		entries = []
		if isinstance(old, dict):
			raw = old.get("entries", [])
			if isinstance(raw, list):
				entries = convert_entries(raw)
		if NEW_SCHEMA not in components:
			components[NEW_SCHEMA] = {"entries": entries}
		changes += 1
	for old_key, new_key in KEY_RENAMES:
		if old_key in components:
			val = components.pop(old_key)
			if new_key not in components:
				components[new_key] = val
			changes += 1
	return changes


def migrate_document(doc: dict[str, Any]) -> int:
	changed = 0
	entities = doc.get("entities")
	if not isinstance(entities, list):
		return 0
	for ent in entities:
		if not isinstance(ent, dict):
			continue
		comps = ent.get("components")
		if isinstance(comps, dict):
			changed += migrate_components(comps)
	return changed


def migrate_file(path: Path, dry_run: bool) -> int:
	text = path.read_text(encoding="utf-8")
	try:
		data = json.loads(text)
	except json.JSONDecodeError as exc:
		print(f"skip {path}: invalid JSON ({exc})", file=sys.stderr)
		return 0
	if not isinstance(data, dict):
		return 0
	n = migrate_document(data)
	if n == 0:
		return 0
	if dry_run:
		print(f"would migrate {path} ({n} component(s))")
		return n
	path.write_text(json.dumps(data, indent=4) + "\n", encoding="utf-8")
	print(f"migrated {path} ({n} component(s))")
	return n


def main() -> int:
	parser = argparse.ArgumentParser(description=__doc__)
	parser.add_argument("paths", nargs="+", type=Path, help=".rig file(s) or directories")
	parser.add_argument("-r", "--recursive", action="store_true", help="Walk directories")
	parser.add_argument("-n", "--dry-run", action="store_true", help="Report only")
	args = parser.parse_args()

	files: list[Path] = []
	for p in args.paths:
		if p.is_file() and p.suffix.lower() == ".rig":
			files.append(p)
		elif p.is_dir():
			pattern = "**/*.rig" if args.recursive else "*.rig"
			files.extend(sorted(p.glob(pattern)))
		else:
			print(f"skip {p}: not a .rig file or directory", file=sys.stderr)

	total = 0
	for f in files:
		total += migrate_file(f, args.dry_run)
	if total == 0:
		print("no legacy plotter schema keys found")
	return 0


if __name__ == "__main__":
	raise SystemExit(main())
