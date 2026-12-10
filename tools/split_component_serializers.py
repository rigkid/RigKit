#!/usr/bin/env python3
"""Split packs/rigSystems ComponentSerializers.cpp into domain translation units.

Expects the monolith at packs/rigSystems/src/ComponentSerializers.cpp.
Writes Geometry / RenderScene / UiTextPaint / SpatialTail TUs plus a thin registrar.
"""
from __future__ import annotations

import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "packs" / "rigSystems" / "src"
MONO = SRC / "ComponentSerializers.cpp"

INCLUDES = """#include "ComponentSerializers.h"
#include "ComponentSerializersDetail.h"

#include "core/TypeJson.h"
#include "AddSerializer.h"
#include "CAnchor.h"
#include "CArc.h"
#include "CAssetRef.h"
#include "CCamera.h"
#include "CCurve.h"
#include "CDrawStyle.h"
#include "CEdgeSelection.h"
#include "CEllipse.h"
#include "CFaceSelection.h"
#include "CFontFace.h"
#include "CGroup.h"
#include "CGuide.h"
#include "CImageFit.h"
#include "CIndexedAtlas.h"
#include "CInstance.h"
#include "CLayer.h"
#include "CLight.h"
#include "CLine.h"
#include "CMesh.h"
#include "CNurbsSurface.h"
#include "COrbitDrive.h"
#include "CPaintClip.h"
#include "CPaintFilter.h"
#include "CPaintFilterStep.h"
#include "CPaintLibrary.h"
#include "CPaintMarker.h"
#include "CPaintMarkers.h"
#include "CPaintMask.h"
#include "CPaintOrder.h"
#include "CPaintPattern.h"
#include "CPalette.h"
#include "CPath.h"
#include "CPolygon.h"
#include "CRectangle.h"
#include "CRegularPolygon.h"
#include "CRelationship.h"
#include "CRenderBlend.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CRenderVisibility.h"
#include "CRing.h"
#include "CSelectable.h"
#include "CSpatialFrame.h"
#include "CSpline.h"
#include "CSpline3d.h"
#include "CStar.h"
#include "CTags.h"
#include "CText.h"
#include "CTextPath.h"
#include "CTransform.h"
#include "CUiPanel.h"
#include "EntityIdRemap.h"
#include "MeshEdge.h"
#include "MeshFaces.h"
#include "PathEllipticArc.h"
#include "ProjectJson.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>
"""

# Inclusive 1-based line ranges in the monolith (body inside anonymous namespace).
# Multi-range chunks keep helpers with their callers:
# - writeMeshEdges/readMeshEdges live with EdgeSelection (RenderScene), not Geometry.
# - readUiToken template stays wholly in UiTextPaint (starts at line 1519).
RANGES: dict[str, list[tuple[int, int]]] = {
	"geometry": [(77, 457), (482, 641)],
	# Mesh-edge helpers with EdgeSelection; LayerVisible deserialize is
	# physically after UiAction in the monolith but belongs with Layer serializers.
	"render_scene": [(458, 480), (643, 1518), (1710, 1714)],
	"ui_text_paint": [(1519, 1709), (1715, 2618)],
	"spatial_tail": [(2619, 2735)],
}

# Which chunk owns each serialize* function for registration routing.
FN_TO_CHUNK: dict[str, str] = {}


def chunk_for_serial_fn(name: str) -> str:
	if name in FN_TO_CHUNK:
		return FN_TO_CHUNK[name]
	# Heuristic from component name embedded in function.
	n = name.removeprefix("serialize").removeprefix("deserialize")
	if n in (
		"Transform",
		"Rectangle",
		"Ellipse",
		"Line",
		"Polygon",
		"RegularPolygon",
		"Star",
		"Arc",
		"Spline",
		"Spline3d",
		"NurbsSurface",
		"Ring",
		"Mesh",
	):
		return "geometry"
	if n in (
		"Camera",
		"Light",
		"LightShading",
		"Environment",
		"RenderMaterial",
		"Palette",
		"PaletteShade",
		"IndexedAtlas",
		"FaceSelection",
		"EdgeSelection",
		"DrawStyle",
		"StrokeStyle",
		"StrokeStyleLegacy",
		"Relationship",
		"Guide",
		"Path",
		"Tags",
		"Layer",
		"LayerVisible",
		"RenderVisibility",
		"ImageFit",
		"RenderBlend",
	):
		return "render_scene"
	if n in (
		"UiPanel",
		"UiGroup",
		"UiControl",
		"UiAction",
		"AssetRef",
		"Text",
		"TextPath",
		"FontFace",
		"Instance",
		"PaintClip",
		"PaintMask",
		"PaintMarkers",
		"PaintMarker",
		"PaintPattern",
		"PaintOrder",
		"PaintFilter",
		"PaintFilterStep",
		"PaintLibrary",
		"Curve",
	):
		return "ui_text_paint"
	if n in ("SpatialFrame", "Anchor", "OrbitDrive"):
		return "spatial_tail"
	raise KeyError(f"unmapped serializer function {name}")


def slice_ranges(lines: list[str], ranges: list[tuple[int, int]]) -> str:
	parts: list[str] = []
	for lo, hi in ranges:
		parts.append("".join(lines[lo - 1 : hi]))
	return "".join(parts)


def ensure_monolith() -> None:
	"""Restore ComponentSerializers.cpp from HEAD if it is already a thin registrar."""
	text = MONO.read_text(encoding="utf-8")
	if "bool serializeTransform(" in text and "void registerInto(" in text:
		return
	print("ComponentSerializers.cpp is not a monolith; restoring from HEAD...", file=sys.stderr)
	subprocess.check_call(
		["git", "-C", str(SRC.parent), "checkout", "--", "src/ComponentSerializers.cpp"]
	)


def main() -> None:
	ensure_monolith()
	text = MONO.read_text(encoding="utf-8")
	lines = text.splitlines(keepends=True)

	# Build fn->chunk map from serialize* declarations in each range.
	for chunk, ranges in RANGES.items():
		for lo, hi in ranges:
			for i in range(lo - 1, hi):
				m = re.match(r"bool (serialize\w+)\(", lines[i])
				if m:
					FN_TO_CHUNK[m.group(1)] = chunk

	reg_start = next(i for i, ln in enumerate(lines) if "void registerInto(" in ln)
	depth = 0
	reg_end = reg_start
	for i in range(reg_start, len(lines)):
		depth += lines[i].count("{") - lines[i].count("}")
		if i > reg_start and depth == 0:
			reg_end = i
			break
	reg_lines = lines[reg_start + 1 : reg_end]

	reg_by_chunk: dict[str, list[str]] = {k: [] for k in RANGES}
	reg_prefix = [
		"\tusing project::addBoolMemberSerializer;\n",
		"\tusing project::addMarkerSerializer;\n",
		"\tusing project::addSerializer;\n",
		"\tusing project::EntityIdMap;\n\n",
	]

	def reg_statements() -> list[str]:
		stmts: list[str] = []
		cur: list[str] = []
		paren = 0
		for ln in reg_lines:
			if ln.strip().startswith("using project::"):
				continue
			if not ln.strip():
				continue
			# Whole multi-line addSerializer(...) / addMarker... units.
			cur.append(ln)
			paren += ln.count("(") - ln.count(")")
			if paren <= 0 and cur:
				stmts.append("".join(cur))
				cur = []
				paren = 0
		if cur:
			stmts.append("".join(cur))
		return stmts

	for stmt in reg_statements():
		m = re.search(r"\bserialize([A-Za-z0-9]+)\b", stmt)
		if not m:
			# Marker / bool-member registrations without serialize* name.
			reg_by_chunk["render_scene"].append(stmt)
			continue
		fn = "serialize" + m.group(1)
		try:
			ch = chunk_for_serial_fn(fn)
		except KeyError:
			ch = "render_scene"
		reg_by_chunk[ch].append(stmt)

	detail_h = """#pragma once

namespace rigkit {
namespace project {
class ComponentSerializerRegistry;

namespace serializers_detail {

void registerGeometrySerializers(ComponentSerializerRegistry& registry);
void registerRenderSceneSerializers(ComponentSerializerRegistry& registry);
void registerUiTextPaintSerializers(ComponentSerializerRegistry& registry);
void registerSpatialTailSerializers(ComponentSerializerRegistry& registry);

} // namespace serializers_detail
} // namespace project
} // namespace rigkit
"""
	(SRC / "ComponentSerializersDetail.h").write_text(detail_h, encoding="utf-8")

	chunk_to_fn = {
		"geometry": "registerGeometrySerializers",
		"render_scene": "registerRenderSceneSerializers",
		"ui_text_paint": "registerUiTextPaintSerializers",
		"spatial_tail": "registerSpatialTailSerializers",
	}

	outfile_names = {
		"geometry": "ComponentSerializersGeometry.cpp",
		"render_scene": "ComponentSerializersRenderScene.cpp",
		"ui_text_paint": "ComponentSerializersUiTextPaint.cpp",
		"spatial_tail": "ComponentSerializersSpatialTail.cpp",
	}

	for chunk, ranges in RANGES.items():
		body = slice_ranges(lines, ranges)
		# Ensure a blank line between discontinuous ranges when both end/start mid-file.
		if not body.endswith("\n"):
			body += "\n"
		reg_body = "".join(reg_prefix) + "".join(reg_by_chunk[chunk])

		out = (
			INCLUDES
			+ "\nnamespace rigkit {\nnamespace {\n\n"
			+ "using project::entityIdFromString;\n"
			+ "using project::EntityIdMap;\n"
			+ "using project::entityIdString;\n"
			+ "using project::ordered_json;\n\n"
			+ body
			+ "\n} // namespace\n\n"
			+ "namespace project {\nnamespace serializers_detail {\n\n"
			+ "void "
			+ chunk_to_fn[chunk]
			+ "(ComponentSerializerRegistry& registry) {\n"
			+ reg_body
			+ "}\n\n"
			+ "} // namespace serializers_detail\n"
			+ "} // namespace project\n"
			+ "} // namespace rigkit\n"
		)
		(SRC / outfile_names[chunk]).write_text(out, encoding="utf-8")

	thin = """#include "ComponentSerializers.h"
#include "ComponentSerializersDetail.h"

namespace rigkit {
namespace project {

void registerComponentSerializers(ComponentSerializerRegistry& registry) {
	serializers_detail::registerGeometrySerializers(registry);
	serializers_detail::registerRenderSceneSerializers(registry);
	serializers_detail::registerUiTextPaintSerializers(registry);
	serializers_detail::registerSpatialTailSerializers(registry);
}

} // namespace project
} // namespace rigkit
"""
	MONO.write_text(thin, encoding="utf-8")
	print("Wrote split serializers under", SRC)
	for name in outfile_names.values():
		path = SRC / name
		nlines = sum(1 for _ in path.open(encoding="utf-8"))
		print(f"  {name}: {nlines} lines")
	print(f"  ComponentSerializers.cpp: {sum(1 for _ in MONO.open(encoding='utf-8'))} lines (registrar)")


if __name__ == "__main__":
	main()
