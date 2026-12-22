#!/usr/bin/env python3
"""Generate thin --smoke examples for Phase 4/5 CODE packs that lack them."""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACKS = ROOT / "packs"

CMAKE = """cmake_minimum_required(VERSION 3.19)

get_filename_component(_RIGKIT_EXAMPLE_NAME "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
project(${_RIGKIT_EXAMPLE_NAME} VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(RIGKIT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../.." CACHE PATH "Path to RigKit checkout")
if(NOT EXISTS "${RIGKIT_DIR}/CMakeLists.txt")
	message(FATAL_ERROR "RigKit not found at RIGKIT_DIR=${RIGKIT_DIR}")
endif()

add_subdirectory("${RIGKIT_DIR}" "${CMAKE_BINARY_DIR}/rigkit")
add_rigkit_application(SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
"""

MAIN = """#include "app.h"
#include "core/RigKitEngine.h"

#include <memory>

int main(int argc, char* argv[]) {
	auto app = std::make_unique<SmokeApp>();
	rigkit::RigKitEngine engine(std::move(app), {}, argc, argv);
	engine.run();
	return 0;
}
"""

APP_H = """#pragma once

#include "core/U_core.h"

class SmokeApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void draw() override;

  private:
	bool runSmoke() const;

	bool m_smoke = false;
	bool m_smokeRan = false;
};
"""


def write(path: Path, text: str) -> None:
	path.parent.mkdir(parents=True, exist_ok=True)
	if not text.endswith("\n"):
		text += "\n"
	path.write_text(text, encoding="utf-8", newline="\n")


def make_example(
	pack: str,
	name: str,
	deps: list[str],
	includes: list[str],
	registers: list[str],
	smoke_body: str,
	desc: str,
) -> None:
	ex = PACKS / pack / "examples" / name
	dep_json = [
		{"name": d, "url": f"https://github.com/rigkid/{d}.git", "ref": "main"} for d in deps
	]
	write(ex / "CMakeLists.txt", CMAKE)
	write(ex / "app.h", APP_H)
	write(ex / "main.cpp", MAIN)
	write(
		ex / "app.json",
		json.dumps(
			{
				"name": name,
				"version": "0.1.0",
				"license": "MIT",
				"description": desc,
				"window": {"width": 640, "height": 480, "title": name},
				"dependencies": dep_json,
			},
			indent=2,
		)
		+ "\n",
	)
	write(
		ex / "README.md",
		f"""# {name}

{desc}

```bash
cmake -S packs/{pack}/examples/{name} -B packs/{pack}/examples/{name}/build
cmake --build packs/{pack}/examples/{name}/build --target {name}
./packs/{pack}/examples/{name}/build/bin/{name} --smoke
```

Host notes: https://github.com/rigkid/RigKit/blob/main/docs/mobile-vr-sdks.md
""",
	)
	inc = "\n".join(f'#include "{h}"' for h in includes)
	reg = "\n\t\t".join(f"packs->registerPack<rigkit::{r}>();" for r in registers)
	write(
		ex / "app.cpp",
		f"""#include "app.h"

#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/CommandLineArgs.h"
{inc}

#include <cstdlib>
#include <spdlog/spdlog.h>

void SmokeApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {{
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {{
		m_smoke = true;
	}}
}}

void SmokeApp::setup() {{
	spdlog::info("{name} - {pack} smoke");
	if (auto* packs = m_engine->getPackManager()) {{
		{reg}
		packs->initAll();
		packs->setupAll();
	}}
}}

bool SmokeApp::runSmoke() const {{
{smoke_body}
}}

void SmokeApp::draw() {{
	if (m_smoke && !m_smokeRan) {{
		m_smokeRan = true;
		std::exit(runSmoke() ? 0 : 1);
	}}
}}
""",
	)
	print(f"wrote {ex}")


def main() -> None:
	make_example(
		"rigSplat",
		"example-splat",
		["rigComponent", "rigRendering", "rigSplatComponent", "rigSplat"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigRendering/src/rigRendering.h",
			"packs/rigSplatComponent/src/rigSplatComponent.h",
			"packs/rigSplat/src/SplatLoader.h",
			"packs/rigSplat/src/rigSplat.h",
		],
		["rigComponent", "rigSplatComponent", "rigRendering", "rigSplat"],
		"""	std::string err;
	int count = 0;
	if (rigkit::splat::loadPlyHeader("missing-fixture.ply", count, err)) {
		spdlog::error("example-splat --smoke: expected missing PLY to fail");
		return false;
	}
	spdlog::info("example-splat --smoke: PASSED (honest miss: {})", err);
	return true;""",
		"rigSplat smoke - PLY header miss path",
	)

	make_example(
		"rigOpenXr",
		"example-openxr",
		["rigComponent", "rigVrComponent", "rigRendering", "rigVulkan", "rigOpenXr"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigVrComponent/src/rigVrComponent.h",
			"packs/rigRendering/src/rigRendering.h",
			"packs/rigVulkan/src/rigVulkan.h",
			"packs/rigOpenXr/src/rigOpenXr.h",
		],
		["rigComponent", "rigVrComponent", "rigRendering", "rigVulkan", "rigOpenXr"],
		"""	auto* packs = m_engine->getPackManager();
	auto oxr = packs ? packs->getPack<rigkit::rigOpenXr>() : nullptr;
	if (!oxr) {
		spdlog::error("example-openxr --smoke: rigOpenXr missing");
		return false;
	}
#if defined(RIGKIT_HAS_OPENXR)
	spdlog::info("example-openxr --smoke: PASSED (loader linked; available={})", oxr->available());
	return true;
#else
	if (oxr->available()) {
		spdlog::error("example-openxr --smoke: expected available=false without OpenXR SDK");
		return false;
	}
	spdlog::info("example-openxr --smoke: PASSED (OpenXR unavailable as expected)");
	return true;
#endif""",
		"rigOpenXr smoke - honest unavailable without runtime",
	)

	make_example(
		"rigFloorplan",
		"example-floorplan",
		["rigComponent", "rigBimComponent", "rigFloorplan"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigBimComponent/src/rigBimComponent.h",
			"packs/rigFloorplan/src/rigFloorplan.h",
		],
		["rigComponent", "rigBimComponent", "rigFloorplan"],
		"""	auto* packs = m_engine->getPackManager();
	if (!packs || !packs->getPack<rigkit::rigFloorplan>()) {
		spdlog::error("example-floorplan --smoke: pack missing");
		return false;
	}
	spdlog::info("example-floorplan --smoke: PASSED (pack registered)");
	return true;""",
		"rigFloorplan smoke",
	)

	make_example(
		"rigCabinet",
		"example-cabinet",
		["rigComponent", "rigCommerceComponent", "rigBimComponent", "rigCabinet"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigCommerceComponent/src/rigCommerceComponent.h",
			"packs/rigBimComponent/src/rigBimComponent.h",
			"packs/rigCabinet/src/rigCabinet.h",
		],
		["rigComponent", "rigCommerceComponent", "rigBimComponent", "rigCabinet"],
		"""	auto* packs = m_engine->getPackManager();
	if (!packs || !packs->getPack<rigkit::rigCabinet>()) {
		spdlog::error("example-cabinet --smoke: pack missing");
		return false;
	}
	spdlog::info("example-cabinet --smoke: PASSED (pack registered)");
	return true;""",
		"rigCabinet smoke",
	)

	make_example(
		"rigCapture",
		"example-capture",
		["rigComponent", "rigCapture"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigCapture/src/rigCapture.h",
		],
		["rigComponent", "rigCapture"],
		"""	auto* packs = m_engine->getPackManager();
	auto cap = packs ? packs->getPack<rigkit::rigCapture>() : nullptr;
	if (!cap) {
		spdlog::error("example-capture --smoke: pack missing");
		return false;
	}
	if (cap->available()) {
		spdlog::error("example-capture --smoke: expected available=false on desktop");
		return false;
	}
	spdlog::info("example-capture --smoke: PASSED (unavailable on desktop)");
	return true;""",
		"rigCapture smoke - desktop unavailable",
	)

	make_example(
		"rigBle",
		"example-ble",
		["rigComponent", "rigSensorComponent", "rigBle"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigSensorComponent/src/rigSensorComponent.h",
			"packs/rigBle/src/rigBle.h",
		],
		["rigComponent", "rigSensorComponent", "rigBle"],
		"""	auto* packs = m_engine->getPackManager();
	auto ble = packs ? packs->getPack<rigkit::rigBle>() : nullptr;
	if (!ble) {
		spdlog::error("example-ble --smoke: pack missing");
		return false;
	}
	ble->client().injectReading(1.25f);
	float m = 0.f;
	if (!ble->client().readMetres(m) || m < 1.2f) {
		spdlog::error("example-ble --smoke: inject/read failed");
		return false;
	}
	spdlog::info("example-ble --smoke: PASSED (injected {:.2f}m)", m);
	return true;""",
		"rigBle smoke - injectReading path",
	)

	make_example(
		"rigHttp",
		"example-http",
		["rigComponent", "rigNet", "rigHttp"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigHttp/src/HttpClient.h",
			"packs/rigHttp/src/rigHttp.h",
		],
		["rigComponent", "rigHttp"],
		"""	rigkit::http::HttpClient client;
	spdlog::info("example-http --smoke: HttpClient available={}", client.available());
	spdlog::info("example-http --smoke: PASSED (honest curl availability)");
	return true;""",
		"rigHttp smoke - libcurl availability",
	)

	make_example(
		"rigMobileUi",
		"example-mobileUi",
		["rigComponent", "rigGui", "rigRendering", "rigMobileUi"],
		[
			"packs/rigComponent/src/rigComponent.h",
			"packs/rigGui/src/rigGui.h",
			"packs/rigRendering/src/rigRendering.h",
			"packs/rigMobileUi/src/MobileUiPresenter.h",
			"packs/rigMobileUi/src/rigMobileUi.h",
		],
		["rigComponent", "rigGui", "rigRendering", "rigMobileUi"],
		"""	auto* packs = m_engine->getPackManager();
	if (!packs || !packs->getPack<rigkit::rigMobileUi>()) {
		spdlog::error("example-mobileUi --smoke: pack missing");
		return false;
	}
	rigkit::mobileui::MobileUiPresenter presenter;
	(void)presenter;
	spdlog::info("example-mobileUi --smoke: PASSED (presenter constructed)");
	return true;""",
		"rigMobileUi smoke",
	)

	print("done")


if __name__ == "__main__":
	main()
