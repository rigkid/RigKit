#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "packs"
PACKS = {
	"rigFloorplan": "RIGKIT_HAS_RIGFLOORPLAN",
	"rigCabinet": "RIGKIT_HAS_RIGCABINET",
	"rigMobileUi": "RIGKIT_HAS_RIGMOBILEUI",
	"rigCapture": "RIGKIT_HAS_RIGCAPTURE",
	"rigBle": "RIGKIT_HAS_RIGBLE",
	"rigHttp": "RIGKIT_HAS_RIGHTTP",
	"rigSplatComponent": "RIGKIT_HAS_RIGSPLATCOMPONENT",
	"rigVrComponent": "RIGKIT_HAS_RIGVRCOMPONENT",
	"rigBimComponent": "RIGKIT_HAS_RIGBIMCOMPONENT",
	"rigCommerceComponent": "RIGKIT_HAS_RIGCOMMERCECOMPONENT",
	"rigSensorComponent": "RIGKIT_HAS_RIGSENSORCOMPONENT",
	"rigPlaceComponent": "RIGKIT_HAS_RIGPLACECOMPONENT",
}

for pack, macro in PACKS.items():
	path = ROOT / pack / "CMakeLists.txt"
	text = path.read_text(encoding="utf-8")
	if macro in text:
		print(f"ok {pack}")
		continue
	line = f"target_compile_definitions(${{PACK_NAME}} PUBLIC {macro}=1)\n"
	needle = "target_include_directories(${PACK_NAME} PUBLIC"
	if needle not in text:
		print(f"skip {pack}: no include dirs line")
		continue
	text = text.replace(needle, line + needle, 1)
	path.write_text(text, encoding="utf-8", newline="\n")
	print(f"patched {pack}")
