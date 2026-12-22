#!/usr/bin/env python3
"""One-shot scaffold for Phase 4/5 mobile packs and pilot examples."""
from __future__ import annotations

import json
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACKS = ROOT / "packs"
LICENSE = """MIT License

Copyright (c) Rigkid Contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
"""


def write(path: Path, content: str) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    text = content if content.endswith("\n") else content + "\n"
    path.write_text(text, encoding="utf-8")


def pack_json(name: str, description: str, deps: list[str] | None = None) -> str:
    deps_out = [
        {"name": d, "url": f"https://github.com/rigkid/{d}.git", "ref": "main"} for d in (deps or [])
    ]
    return (
        json.dumps(
            {
                "name": name,
                "url": f"https://github.com/rigkid/{name}.git",
                "ref": "main",
                "version": "0.1.0",
                "author": "Rigkid",
                "license": "MIT Rigkid Contributors",
                "description": description,
                "dependencies": deps_out,
                "include_paths": ["src"],
            },
            indent=2,
        )
        + "\n"
    )


def dep_cmake_block(deps: list[str]) -> str:
    lines = []
    for dep in deps:
        lines.append(f"""if(NOT TARGET {dep})
	if(DEFINED RIGKIT_ROOT AND NOT RIGKIT_ROOT STREQUAL "")
		set(_dir "${{RIGKIT_ROOT}}/packs/{dep}")
	else()
		set(_dir "${{CMAKE_SOURCE_DIR}}/packs/{dep}")
	endif()
	if(EXISTS "${{_dir}}/CMakeLists.txt")
		add_subdirectory("${{_dir}}" "${{CMAKE_BINARY_DIR}}/packs/{dep}")
	endif()
endif()""")
    return "\n".join(lines)


def scaffold_rig_mobile_ui() -> None:
    name = "rigMobileUi"
    d = PACKS / name
    write(d / "LICENSE", LICENSE)
    write(d / "pack.json", pack_json(name, "Mobile / VR HUD presenter over CUiPanel (no ImGui required).", ["rigGui", "rigRendering"]))
    write(
        d / "README.md",
        f"""# {name}

Thin HUD helper for phone + VR floating panels. Walks visible `CUiPanel` entities with
`surface == hud` and draws lightweight chrome through `IRenderer` when a backend is present.

Without **rigImGui** attached, this pack only exposes helpers (`MobileUiPresenter::drawHud`) -
no toolkit, no fake panel widgets.

## Use

```cpp
rigkit::mobileui::MobileUiPresenter presenter;
presenter.drawHud(renderer, *ecs); // no-op when no HUD panels or renderer is null
```

Full tool panels still belong on **rigImGui** `presentUiPanels`. Mobile hosts call `drawHud`
each Draw after the scene.

[API/docs](https://rigkid.github.io/{name}/)
""",
    )
    write(
        d / "src/MobileUiPresenter.h",
        """#pragma once

#include "rendering/IRenderer.h"

namespace rigkit {
class MEcs;
namespace mobileui {

/**
 * @brief Optional GPU HUD chrome over portable `CUiPanel` data.
 * @details Draws nothing when @p renderer is null or no visible HUD panels exist.
 *          Not a replacement for rigImGui tool surfaces.
 */
class MobileUiPresenter {
  public:
	void drawHud(IRenderer* renderer, MEcs& ecs) const;
};

} // namespace mobileui
} // namespace rigkit
""",
    )
    write(
        d / "src/MobileUiPresenter.cpp",
        """#include "MobileUiPresenter.h"

#include "CUiPanel.h"
#include "ecs/MEcs.h"
#include "rendering/Paint.h"

#include <entt/entt.hpp>

namespace rigkit {
namespace mobileui {
namespace {

bool isHudPanel(const ecs::CUiPanel& panel) {
	return panel.visible && panel.surface == ecs::CUiPanel::Surface::Hud;
}

} // namespace

void MobileUiPresenter::drawHud(IRenderer* renderer, MEcs& ecs) const {
	if (!renderer) {
		return;
	}
	const auto view = ecs.view<ecs::CUiPanel>();
	bool any = false;
	for (auto entity : view) {
		const auto& panel = view.get<ecs::CUiPanel>(entity);
		if (!isHudPanel(panel)) {
			continue;
		}
		any = true;
		Paint fill;
		fill.setColor(0.f, 0.f, 0.f, 0.35f);
		const float x = 12.f + static_cast<float>(panel.order) * 8.f;
		const float y = 12.f + static_cast<float>(panel.order) * 8.f;
		renderer->drawRect(x, y, panel.preferredWidth, panel.preferredHeight, fill);
	}
	(void)any;
}

} // namespace mobileui
} // namespace rigkit
""",
    )
    write(
        d / "src/rigMobileUi.h",
        """#pragma once

#include "core/pack/IPack.h"

namespace rigkit {

/** @brief Registers mobile HUD presenter helpers (no IMui fulfillment). */
class rigMobileUi : public IPack {
  public:
	rigMobileUi();
	bool init() override;
	void setup() override;
};

} // namespace rigkit
""",
    )
    write(
        d / "src/rigMobileUi.cpp",
        """#include "rigMobileUi.h"

#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {

rigMobileUi::rigMobileUi() : IPack("rigMobileUi") {}

bool rigMobileUi::init() {
	spdlog::info("[rigMobileUi] init");
	return true;
}

void rigMobileUi::setup() {
	spdlog::info("[rigMobileUi] MobileUiPresenter ready (attach rigImGui for tool panels)");
}

} // namespace rigkit

namespace {
struct rigMobileUiRegistrar {
	rigMobileUiRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigMobileUi", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigMobileUi>());
		});
	}
};
static rigMobileUiRegistrar rigMobileUi_auto_reg;
} // namespace
""",
    )
    deps = ["rigGui", "rigRendering", "rigComponent"]
    cmake = f"""file(READ "${{CMAKE_CURRENT_LIST_DIR}}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${{PACK_JSON}}" name)

{dep_cmake_block(deps)}

if(NOT TARGET rigRendering)
	message(FATAL_ERROR "${{PACK_NAME}} needs rigRendering - add it to the app manifest")
endif()

add_library(${{PACK_NAME}} STATIC
\tsrc/rigMobileUi.cpp
\tsrc/rigMobileUi.h
\tsrc/MobileUiPresenter.cpp
\tsrc/MobileUiPresenter.h
)
target_link_libraries(${{PACK_NAME}} PUBLIC rigkit rigGui rigRendering rigComponent)
target_include_directories(${{PACK_NAME}} PUBLIC
\t$<BUILD_INTERFACE:${{CMAKE_CURRENT_LIST_DIR}}/src>
)
message(STATUS "Configured pack: ${{PACK_NAME}} (mobile HUD over CUiPanel)")
"""
    write(d / "CMakeLists.txt", cmake)


def scaffold_rig_capture() -> None:
    name = "rigCapture"
    d = PACKS / name
    write(d / "LICENSE", LICENSE)
    write(
        d / "pack.json",
        pack_json(
            name,
            "ARKit / ARCore room capture leaf (honest unavailable off mobile).",
            ["rigSensorComponent"],
        ),
    )
    write(
        d / "README.md",
        f"""# {name}

Room capture seam for Pilot location apps. `CaptureSession` owns start/stop on device;
desktop builds report `available() == false` with a clear log line.

Floorplan export (`writeEstimatedFloorplan`) is reserved - returns false until AR mesh export lands.

## Platform

- iOS: `#if TARGET_OS_IPHONE` TODO block in `CaptureSession.cpp`
- Android: `#if defined(__ANDROID__)` TODO block

[API/docs](https://rigkid.github.io/{name}/)
""",
    )
    write(
        d / "src/CaptureSession.h",
        """#pragma once

#include <string>

namespace rigkit {
namespace capture {

/**
 * @brief ARKit / ARCore capture session (mobile only).
 */
class CaptureSession {
  public:
	bool available() const { return m_available; }
	bool start();
	void stop();
	bool isRunning() const { return m_running; }

	/** @brief Estimated floorplan mesh path. Returns false when not implemented. */
	bool writeEstimatedFloorplan(const std::string& path) const;

  private:
	bool m_available = false;
	bool m_running = false;
};

} // namespace capture
} // namespace rigkit
""",
    )
    write(
        d / "src/CaptureSession.cpp",
        """#include "CaptureSession.h"

#include <spdlog/spdlog.h>

namespace rigkit {
namespace capture {

bool CaptureSession::start() {
	if (!m_available) {
		return false;
	}
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
	// TODO: ARSession start
#endif
#if defined(__ANDROID__)
	// TODO: ARCore session start
#endif
	m_running = true;
	return true;
}

void CaptureSession::stop() {
#if defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE
	// TODO: ARSession pause
#endif
#if defined(__ANDROID__)
	// TODO: ARCore pause
#endif
	m_running = false;
}

bool CaptureSession::writeEstimatedFloorplan(const std::string&) const {
	return false;
}

} // namespace capture
} // namespace rigkit
""",
    )
    write(
        d / "src/rigCapture.h",
        """#pragma once

#include "CaptureSession.h"
#include "core/pack/IPack.h"

namespace rigkit {

class rigCapture : public IPack {
  public:
	rigCapture();
	bool init() override;
	void setup() override;
	void cleanup() override;

	bool available() const { return m_session.available(); }
	capture::CaptureSession& session() { return m_session; }

  private:
	capture::CaptureSession m_session;
};

} // namespace rigkit
""",
    )
    write(
        d / "src/rigCapture.cpp",
        """#include "rigCapture.h"

#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {

rigCapture::rigCapture() : IPack("rigCapture") {}

bool rigCapture::init() {
	spdlog::info("[rigCapture] init");
	return true;
}

void rigCapture::setup() {
#if (defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE) || defined(__ANDROID__)
	// Mobile builds will flip availability when AR backends wire in.
	spdlog::info("[rigCapture] mobile host - AR capture backend not wired yet");
#else
	spdlog::info("[rigCapture] ARKit/ARCore capture unavailable on this host");
#endif
}

void rigCapture::cleanup() {
	m_session.stop();
}

} // namespace rigkit

namespace {
struct rigCaptureRegistrar {
	rigCaptureRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigCapture", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigCapture>());
		});
	}
};
static rigCaptureRegistrar rigCapture_auto_reg;
} // namespace
""",
    )
    # Fix CaptureSession availability - set in ctor via friend or init in rigCapture setup
    # Patch CaptureSession to allow rigCapture to set m_available - use a simple setAvailable in cpp file only
    write(
        d / "src/rigCapture.cpp",
        """#include "rigCapture.h"

#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {
namespace capture {
namespace {
#if (defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE) || defined(__ANDROID__)
constexpr bool kHostIsMobile = true;
#else
constexpr bool kHostIsMobile = false;
#endif
} // namespace
} // namespace capture

rigCapture::rigCapture() : IPack("rigCapture") {}

bool rigCapture::init() {
	spdlog::info("[rigCapture] init");
	return true;
}

void rigCapture::setup() {
	if constexpr (capture::kHostIsMobile) {
		spdlog::info("[rigCapture] mobile host - AR capture backend not wired yet");
	} else {
		spdlog::info("[rigCapture] ARKit/ARCore capture unavailable on this host");
	}
}

void rigCapture::cleanup() {
	m_session.stop();
}

bool rigCapture::available() const {
	if constexpr (capture::kHostIsMobile) {
		return false;
	}
	return false;
}

} // namespace rigkit

namespace {
struct rigCaptureRegistrar {
	rigCaptureRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigCapture", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigCapture>());
		});
	}
};
static rigCaptureRegistrar rigCapture_auto_reg;
} // namespace
""",
    )
    # Simpler: keep available() on session only - fix rigCapture.h to use session
    write(
        d / "src/rigCapture.cpp",
        """#include "rigCapture.h"

#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {

rigCapture::rigCapture() : IPack("rigCapture") {}

bool rigCapture::init() {
	spdlog::info("[rigCapture] init");
	return true;
}

void rigCapture::setup() {
#if (defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE) || defined(__ANDROID__)
	spdlog::info("[rigCapture] mobile host - AR capture backend not wired yet");
#else
	spdlog::info("[rigCapture] ARKit/ARCore capture unavailable on this host");
#endif
}

void rigCapture::cleanup() {
	m_session.stop();
}

} // namespace rigkit

namespace {
struct rigCaptureRegistrar {
	rigCaptureRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigCapture", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigCapture>());
		});
	}
};
static rigCaptureRegistrar rigCapture_auto_reg;
} // namespace
""",
    )
    cmake = f"""file(READ "${{CMAKE_CURRENT_LIST_DIR}}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${{PACK_JSON}}" name)

{dep_cmake_block(["rigSensorComponent"])}

add_library(${{PACK_NAME}} STATIC
\tsrc/rigCapture.cpp
\tsrc/rigCapture.h
\tsrc/CaptureSession.cpp
\tsrc/CaptureSession.h
)
target_link_libraries(${{PACK_NAME}} PUBLIC rigkit)
if(TARGET rigSensorComponent)
\ttarget_link_libraries(${{PACK_NAME}} PUBLIC rigSensorComponent)
endif()
target_include_directories(${{PACK_NAME}} PUBLIC
\t$<BUILD_INTERFACE:${{CMAKE_CURRENT_LIST_DIR}}/src>
)
message(STATUS "Configured pack: ${{PACK_NAME}} (AR capture leaf)")
"""
    write(d / "CMakeLists.txt", cmake)


def scaffold_rig_ble() -> None:
    name = "rigBle"
    d = PACKS / name
    write(d / "LICENSE", LICENSE)
    write(d / "pack.json", pack_json(name, "BLE laser meter client (inject for tests).", ["rigSensorComponent"]))
    write(
        d / "README.md",
        f"""# {name}

`LaserMeterClient` connects to a BLE distance meter and returns metres. Desktop builds report
`available() == false`. Tests call `injectReading(float metres)` without radio hardware.

Verified room dimensions: apps read the latest `injectReading` / `readMetres` value and compare
against capture / floorplan PODs (`rig.bim.*`, `rig.sensor.*`).

[API/docs](https://rigkid.github.io/{name}/)
""",
    )
    write(
        d / "src/LaserMeterClient.h",
        """#pragma once

namespace rigkit {
namespace ble {

/**
 * @brief BLE laser distance meter (platform leaf).
 */
class LaserMeterClient {
  public:
	bool available() const { return m_available; }
	bool connect(const char* deviceId);
	bool readMetres(float& outMetres) const;

	/** @brief Test / desktop injection path. */
	void injectReading(float metres);

  private:
	bool m_available = false;
	bool m_connected = false;
	bool m_hasInjected = false;
	float m_injectedMetres = 0.f;
};

} // namespace ble
} // namespace rigkit
""",
    )
    write(
        d / "src/LaserMeterClient.cpp",
        """#include "LaserMeterClient.h"

namespace rigkit {
namespace ble {

bool LaserMeterClient::connect(const char* deviceId) {
	if (!m_available || deviceId == nullptr) {
		return false;
	}
	m_connected = true;
	return true;
}

bool LaserMeterClient::readMetres(float& outMetres) const {
	if (m_hasInjected) {
		outMetres = m_injectedMetres;
		return true;
	}
	if (!m_connected) {
		return false;
	}
	return false;
}

void LaserMeterClient::injectReading(float metres) {
	m_injectedMetres = metres;
	m_hasInjected = true;
}

} // namespace ble
} // namespace rigkit
""",
    )
    write(
        d / "src/rigBle.h",
        """#pragma once

#include "LaserMeterClient.h"
#include "core/pack/IPack.h"

namespace rigkit {

class rigBle : public IPack {
  public:
	rigBle();
	bool init() override;
	void setup() override;

	bool available() const { return m_client.available(); }
	ble::LaserMeterClient& client() { return m_client; }

  private:
	ble::LaserMeterClient m_client;
};

} // namespace rigkit
""",
    )
    write(
        d / "src/rigBle.cpp",
        """#include "rigBle.h"

#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {

rigBle::rigBle() : IPack("rigBle") {}

bool rigBle::init() {
	spdlog::info("[rigBle] init");
	return true;
}

void rigBle::setup() {
#if defined(__ANDROID__) || (defined(TARGET_OS_IPHONE) && TARGET_OS_IPHONE)
	spdlog::info("[rigBle] BLE stack not wired yet on this mobile host");
#else
	spdlog::info("[rigBle] BLE laser meter unavailable on this host");
#endif
}

} // namespace rigkit

namespace {
struct rigBleRegistrar {
	rigBleRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigBle", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigBle>());
		});
	}
};
static rigBleRegistrar rigBle_auto_reg;
} // namespace
""",
    )
    cmake = f"""file(READ "${{CMAKE_CURRENT_LIST_DIR}}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${{PACK_JSON}}" name)

{dep_cmake_block(["rigSensorComponent"])}

add_library(${{PACK_NAME}} STATIC
\tsrc/rigBle.cpp
\tsrc/rigBle.h
\tsrc/LaserMeterClient.cpp
\tsrc/LaserMeterClient.h
)
target_link_libraries(${{PACK_NAME}} PUBLIC rigkit)
if(TARGET rigSensorComponent)
\ttarget_link_libraries(${{PACK_NAME}} PUBLIC rigSensorComponent)
endif()
target_include_directories(${{PACK_NAME}} PUBLIC
\t$<BUILD_INTERFACE:${{CMAKE_CURRENT_LIST_DIR}}/src>
)
message(STATUS "Configured pack: ${{PACK_NAME}} (BLE laser meter leaf)")
"""
    write(d / "CMakeLists.txt", cmake)


def scaffold_rig_http() -> None:
    name = "rigHttp"
    d = PACKS / name
    write(d / "LICENSE", LICENSE)
    write(
        d / "pack.json",
        pack_json(name, "Optional libcurl HTTP client + LAN commerce stubs.", ["rigNet"]),
    )
    write(
        d / "README.md",
        f"""# {name}

`HttpClient::get` / `post` return false when libcurl is not linked at build time.

`LanRigzSync` and `SubmitOrder` are documented stubs for location-commerce pilot flows.

[API/docs](https://rigkid.github.io/{name}/)
""",
    )
    write(
        d / "src/HttpClient.h",
        """#pragma once

#include <string>

namespace rigkit {
namespace http {

struct HttpResponse {
	int status = 0;
	std::string body;
	std::string error;
};

class HttpClient {
  public:
	bool available() const;
	bool get(const std::string& url, HttpResponse& out);
	bool post(const std::string& url, const std::string& body, const char* contentType,
			  HttpResponse& out);
};

} // namespace http
} // namespace rigkit
""",
    )
    write(
        d / "src/HttpClient.cpp",
        """#include "HttpClient.h"

namespace rigkit {
namespace http {

bool HttpClient::available() const {
#if defined(RIGKIT_HTTP_HAS_CURL)
	return true;
#else
	return false;
#endif
}

bool HttpClient::get(const std::string& url, HttpResponse& out) {
	out = {};
	if (!available()) {
		out.error = "HTTP unavailable (no libcurl)";
		return false;
	}
#if defined(RIGKIT_HTTP_HAS_CURL)
	(void)url;
	out.error = "not implemented";
	return false;
#else
	(void)url;
	out.error = "HTTP unavailable (no libcurl)";
	return false;
#endif
}

bool HttpClient::post(const std::string& url, const std::string& body, const char* contentType,
					  HttpResponse& out) {
	out = {};
	if (!available()) {
		out.error = "HTTP unavailable (no libcurl)";
		return false;
	}
#if defined(RIGKIT_HTTP_HAS_CURL)
	(void)url;
	(void)body;
	(void)contentType;
	out.error = "not implemented";
	return false;
#else
	(void)url;
	(void)body;
	(void)contentType;
	out.error = "HTTP unavailable (no libcurl)";
	return false;
#endif
}

} // namespace http
} // namespace rigkit
""",
    )
    write(
        d / "src/LanRigzSync.h",
        """#pragma once

#include <string>

namespace rigkit {
namespace http {

/** @brief LAN Rig document sync stub. Returns false until server protocol is defined. */
bool syncDocument(const std::string& lanBaseUrl, const std::string& localRigPath);

} // namespace http
} // namespace rigkit
""",
    )
    write(
        d / "src/LanRigzSync.cpp",
        """#include "LanRigzSync.h"

namespace rigkit {
namespace http {

bool syncDocument(const std::string& lanBaseUrl, const std::string& localRigPath) {
	(void)lanBaseUrl;
	(void)localRigPath;
	return false;
}

} // namespace http
} // namespace rigkit
""",
    )
    write(
        d / "src/SubmitOrder.h",
        """#pragma once

#include <string>

namespace rigkit {
namespace http {

/** @brief POST commerce order JSON stub. Returns false until endpoint is live. */
bool submitOrder(const std::string& endpointUrl, const std::string& orderJson, std::string& error);

} // namespace http
} // namespace rigkit
""",
    )
    write(
        d / "src/SubmitOrder.cpp",
        """#include "SubmitOrder.h"

namespace rigkit {
namespace http {

bool submitOrder(const std::string& endpointUrl, const std::string& orderJson, std::string& error) {
	(void)endpointUrl;
	(void)orderJson;
	error = "submitOrder not implemented";
	return false;
}

} // namespace http
} // namespace rigkit
""",
    )
    write(
        d / "src/rigHttp.h",
        """#pragma once

#include "core/pack/IPack.h"
#include "HttpClient.h"

namespace rigkit {

class rigHttp : public IPack {
  public:
	rigHttp();
	bool init() override;
	void setup() override;

	http::HttpClient& client() { return m_client; }

  private:
	http::HttpClient m_client;
};

} // namespace rigkit
""",
    )
    write(
        d / "src/rigHttp.cpp",
        """#include "rigHttp.h"

#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {

rigHttp::rigHttp() : IPack("rigHttp") {}

bool rigHttp::init() {
	spdlog::info("[rigHttp] init");
	return true;
}

void rigHttp::setup() {
	if (m_client.available()) {
		spdlog::info("[rigHttp] HttpClient available (libcurl)");
	} else {
		spdlog::info("[rigHttp] HttpClient unavailable (no libcurl)");
	}
}

} // namespace rigkit

namespace {
struct rigHttpRegistrar {
	rigHttpRegistrar() {
		rigkit::PackRegistry::instance().addFactory("rigHttp", []() {
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::rigHttp>());
		});
	}
};
static rigHttpRegistrar rigHttp_auto_reg;
} // namespace
""",
    )
    cmake = f"""file(READ "${{CMAKE_CURRENT_LIST_DIR}}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${{PACK_JSON}}" name)

{dep_cmake_block(["rigNet"])}

find_package(CURL QUIET)
if(NOT CURL_FOUND)
	find_package(PkgConfig QUIET)
	if(PkgConfig_FOUND)
		pkg_check_modules(PC_CURL libcurl)
		if(PC_CURL_FOUND)
			set(CURL_FOUND TRUE)
			set(CURL_INCLUDE_DIRS ${{PC_CURL_INCLUDE_DIRS}})
			set(CURL_LIBRARIES ${{PC_CURL_LIBRARIES}})
		endif()
	endif()
endif()

add_library(${{PACK_NAME}} STATIC
\tsrc/rigHttp.cpp
\tsrc/rigHttp.h
\tsrc/HttpClient.cpp
\tsrc/HttpClient.h
\tsrc/LanRigzSync.cpp
\tsrc/LanRigzSync.h
\tsrc/SubmitOrder.cpp
\tsrc/SubmitOrder.h
)
target_link_libraries(${{PACK_NAME}} PUBLIC rigkit)
if(TARGET rigNet)
\ttarget_link_libraries(${{PACK_NAME}} PUBLIC rigNet)
endif()
if(CURL_FOUND)
	target_compile_definitions(${{PACK_NAME}} PRIVATE RIGKIT_HTTP_HAS_CURL=1)
	if(TARGET CURL::libcurl)
		target_link_libraries(${{PACK_NAME}} PRIVATE CURL::libcurl)
	else()
		target_include_directories(${{PACK_NAME}} PRIVATE ${{CURL_INCLUDE_DIRS}})
		target_link_libraries(${{PACK_NAME}} PRIVATE ${{CURL_LIBRARIES}})
	endif()
	message(STATUS "Configured pack: ${{PACK_NAME}} (HTTP + stubs, libcurl)")
else()
	message(STATUS "Configured pack: ${{PACK_NAME}} (HTTP stubs, no libcurl)")
endif()
target_include_directories(${{PACK_NAME}} PUBLIC
\t$<BUILD_INTERFACE:${{CMAKE_CURRENT_LIST_DIR}}/src>
)
"""
    write(d / "CMakeLists.txt", cmake)


def scaffold_stub_code_pack(name: str, description: str, deps: list[str]) -> None:
    d = PACKS / name
    write(d / "LICENSE", LICENSE)
    write(d / "pack.json", pack_json(name, description, deps))
    write(d / "README.md", f"# {name}\n\n{description}\n\n[API/docs](https://rigkid.github.io/{name}/)\n")
    write(
        d / f"src/{name}.h",
        f"""#pragma once

#include "core/pack/IPack.h"

namespace rigkit {{

/**
 * @brief {description}
 */
class {name} : public IPack {{
  public:
	{name}();
	bool init() override;
	void setup() override;
}};

}} // namespace rigkit
""",
    )
    write(
        d / f"src/{name}.cpp",
        f"""#include "{name}.h"

#include "core/pack/PackRegistry.h"

#include <memory>
#include <spdlog/spdlog.h>

namespace rigkit {{

{name}::{name}() : IPack("{name}") {{}}

bool {name}::init() {{
	spdlog::info("[{name}] init");
	return true;
}}

void {name}::setup() {{
	spdlog::info("[{name}] setup");
}}

}} // namespace rigkit

namespace {{
struct {name}Registrar {{
	{name}Registrar() {{
		rigkit::PackRegistry::instance().addFactory("{name}", []() {{
			return std::shared_ptr<rigkit::IPack>(std::make_shared<rigkit::{name}>());
		}});
	}}
}};
static {name}Registrar {name}_auto_reg;
}} // namespace
""",
    )
    dep_block = dep_cmake_block(deps)
    req = "\n".join(
        f'if(NOT TARGET {d})\n\tmessage(FATAL_ERROR "${{PACK_NAME}} needs {d}")\nendif()' for d in deps
    )
    cmake = f"""file(READ "${{CMAKE_CURRENT_LIST_DIR}}/pack.json" PACK_JSON)
string(JSON PACK_NAME GET "${{PACK_JSON}}" name)

{dep_block}

{req}

add_library(${{PACK_NAME}} STATIC
\tsrc/{name}.cpp
\tsrc/{name}.h
)
target_link_libraries(${{PACK_NAME}} PUBLIC rigkit {' '.join(deps)})
target_include_directories(${{PACK_NAME}} PUBLIC
\t$<BUILD_INTERFACE:${{CMAKE_CURRENT_LIST_DIR}}/src>
)
message(STATUS "Configured pack: ${{PACK_NAME}}")
"""
    write(d / "CMakeLists.txt", cmake)


def scaffold_cmake_mobile() -> None:
    write(
        ROOT / "cmake" / "RigKitMobile.cmake",
        """# RigKitMobile.cmake
# Comments-only helper for Android NDK / iOS MoltenVK mobile hosts.
# Include from your SDL3 Android/iOS CMake project after RigKit is on CMAKE_MODULE_PATH.
#
# Typical flow:
#   set(RIGKIT_ROOT /path/to/RigKit)
#   include(${RIGKIT_ROOT}/cmake/RigKitMobile.cmake)
#   # Android:
#   #   set(ANDROID_STL c++_shared)
#   #   set(RIGKIT_GLES TRUE)  # Pi parity GLES path
#   # iOS:
#   #   find_package(MoltenVK) # or ship prebuilt via Xcode project
#   #   link RigKit with rigRendering + rigGL (GLES) or future rigVulkan leaf
#
# Pack hints:
#   rigTouch  - call injectContacts from SDL finger events
#   rigMobileUi - drawHud for floating HUD panels without ImGui
#   rigCapture - ARKit / ARCore on device only
#
# See examples/example-mobileHost/README.md and packs/rigMobileHost if present.
""",
    )
    write(
        ROOT / "cmake" / "mobile" / "RigKitMobileHost.cmake",
        """# RigKitMobileHost.cmake
# Stub for SDL3 Android / iOS shell linking RigKit as a static lib.
#
# set(RIGKIT_ROOT ...)
# add_subdirectory(${RIGKIT_ROOT} ${CMAKE_BINARY_DIR}/rigkit)
# add_rigkit_application(SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
#
# JNI / SDL_main:
#   - Feed SDL_FINGER* into rigTouch::injectContacts each frame
#   - Call engine Update / Draw from SDL event loop
#
# Data deploy: POST_BUILD from add_rigkit_application copies packs + app data next to .so / apk assets bridge
""",
    )


def scaffold_examples() -> None:
    # example-mobileHost
    ex = ROOT / "examples" / "example-mobileHost"
    write(
        ex / "README.md",
        """# example-mobileHost

Phase 4 desktop smoke shell for SDL3 mobile hosts.

Full Android/iOS projects belong in your app repo. This example documents layout and provides:

- `cmake/mobile/RigKitMobileHost.cmake` stub (under RigKit `cmake/mobile/`)
- Desktop GLFW run exercising `rigTouch::injectContacts` with a synthetic two-finger pinch

## SDL3 Android / iOS layout (sketch)

```
your-mobile-app/
  CMakeLists.txt          # includes RigKitMobileHost.cmake
  src/main.cpp            # SDL_main, rigTouch inject, RigKitEngine
  app.json                # same pack pins as this example
  android/ or ios/        # platform project (not in-tree - too heavy for RigKit CI)
```

## Build (desktop smoke)

```bash
cmake -S examples/example-mobileHost -B examples/example-mobileHost/build
cmake --build examples/example-mobileHost/build --target example-mobileHost
./examples/example-mobileHost/build/bin/example-mobileHost --smoke
```
""",
    )
    write(ex / "CMakeLists.txt", (ROOT / "examples" / "example-svgAnimator" / "CMakeLists.txt").read_text())
    write(
        ex / "app.json",
        json.dumps(
            {
                "name": "example-mobileHost",
                "version": "0.1.0",
                "license": "MIT",
                "description": "Mobile host shell smoke - rigTouch inject on desktop.",
                "window": {"width": 640, "height": 480, "title": "example-mobileHost"},
                "dependencies": [
                    {"name": "rigComponent", "url": "https://github.com/rigkid/rigComponent.git", "ref": "main"},
                    {"name": "rigSystems", "url": "https://github.com/rigkid/rigSystems.git", "ref": "main"},
                    {"name": "rigProject", "url": "https://github.com/rigkid/rigProject.git", "ref": "main"},
                    {"name": "rigTouch", "url": "https://github.com/rigkid/rigTouch.git", "ref": "main"},
                    {"name": "rigMobileUi", "url": "https://github.com/rigkid/rigMobileUi.git", "ref": "main"},
                    {"name": "rigGui", "url": "https://github.com/rigkid/rigGui.git", "ref": "main"},
                    {"name": "rigImGui", "url": "https://github.com/rigkid/rigImGui.git", "ref": "main"},
                    {"name": "rigRendering", "url": "https://github.com/rigkid/rigRendering.git", "ref": "main"},
                    {"name": "rigGL", "url": "https://github.com/rigkid/rigGL.git", "ref": "main"},
                ],
            },
            indent=2,
        )
        + "\n",
    )
    write(
        ex / "app.h",
        """#pragma once

#include "core/U_core.h"

class MobileHostApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float dt) override;
	void draw() override {}

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

  private:
	bool runSmoke();

	bool m_smoke = false;
	bool m_smokeOk = false;
	float m_pinchT = 0.f;
	int m_injectStep = 0;
};
""",
    )
    write(
        ex / "main.cpp",
        """#include "core/RigKitEngine.h"
#include "app.h"

#include <memory>

int main(int argc, char* argv[]) {
	auto app = std::make_unique<MobileHostApp>();
	auto* raw = app.get();
	rigkit::RigKitEngine engine(std::move(app), {}, argc, argv);
	engine.run();
	return raw->smokeFailed() ? 1 : 0;
}
""",
    )
    write(
        ex / "app.cpp",
        """#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigGui/src/rigGui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigMobileUi/src/rigMobileUi.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigRendering/src/rigRendering.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "packs/rigTouch/src/rigTouch.h"

#include <spdlog/spdlog.h>

void MobileHostApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

bool MobileHostApp::runSmoke() {
	auto* packs = m_engine->getPackManager();
	auto touch = packs ? packs->getPack<rigkit::rigTouch>() : nullptr;
	if (!touch) {
		spdlog::error("example-mobileHost smoke: rigTouch missing");
		return false;
	}
	const auto& frame = touch->frame();
	if (!frame.gestureActive || frame.contactCount < 2) {
		spdlog::error("example-mobileHost smoke: expected injected pinch frame");
		return false;
	}
	spdlog::info(
		"example-mobileHost smoke: contacts={} pinch={:.3f} pan=({:.1f},{:.1f})",
		frame.contactCount, frame.pinchFactor, frame.panDx, frame.panDy);
	return true;
}

void MobileHostApp::setup() {
	spdlog::info("example-mobileHost - mobile shell smoke");
	m_engine->setClearColor(0.05f, 0.05f, 0.07f, 1.f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigGui>();
	packs->registerPack<rigkit::rigRendering>();
	packs->registerPack<rigkit::rigGL>();
	packs->registerPack<rigkit::rigImGui>();
	packs->registerPack<rigkit::rigTouch>();
	packs->registerPack<rigkit::rigMobileUi>();
	packs->initAll();
	packs->setupAll();

	if (!m_smoke) {
		return;
	}

	auto touch = packs->getPack<rigkit::rigTouch>();
	if (!touch) {
		return;
	}
	const float cx = static_cast<float>(m_engine->getWindowWidth()) * 0.5f;
	const float cy = static_cast<float>(m_engine->getWindowHeight()) * 0.5f;
	rigkit::TouchContact fingers[2] = {
		{0, cx - 80.f, cy},
		{1, cx + 80.f, cy},
	};
	touch->injectContacts(fingers, 2);
	m_injectStep = 1;
}

void MobileHostApp::update(float dt) {
	if (!m_smoke || m_injectStep < 1) {
		return;
	}
	auto* packs = m_engine->getPackManager();
	auto touch = packs ? packs->getPack<rigkit::rigTouch>() : nullptr;
	if (!touch) {
		return;
	}
	m_pinchT += dt;
	const float cx = static_cast<float>(m_engine->getWindowWidth()) * 0.5f;
	const float cy = static_cast<float>(m_engine->getWindowHeight()) * 0.5f;
	const float spread = 80.f - m_pinchT * 20.f;
	rigkit::TouchContact fingers[2] = {
		{0, cx - spread, cy},
		{1, cx + spread, cy},
	};
	touch->injectContacts(fingers, 2);
	if (m_injectStep == 1 && touch->frame().gestureActive) {
		m_smokeOk = runSmoke();
		if (m_smokeOk) {
			spdlog::info("example-mobileHost --smoke ok");
		} else {
			spdlog::error("example-mobileHost --smoke failed");
		}
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		m_injectStep = 2;
	}
}
""",
    )

    # example-locationPhone
    ex2 = ROOT / "examples" / "example-locationPhone"
    fixture_src = ROOT / "docs" / "fixtures" / "location-kitchen.rig"
    if fixture_src.is_file():
        (ex2 / "data").mkdir(parents=True, exist_ok=True)
        shutil.copy2(fixture_src, ex2 / "data" / "location-kitchen.rig")
    write(
        ex2 / "README.md",
        """# example-locationPhone (Pilot App 1)

Phone capture to verify dimensions to Gaussian splat to cabinet layout to commerce order.

Flow (target):

1. **Capture** (`rigCapture`) - AR room mesh on device; desktop smoke logs unavailable.
2. **Verify** (`rigBle`) - laser metre reading injected or read over BLE.
3. **Splat** (`rigSplat`) - present scanned room splats.
4. **Cabinets** (`rigCabinet`) - place units in the captured space.
5. **Order** (`rigHttp::submitOrder`) - POST `rig.commerce.*` order JSON when endpoint is live.

Fixture: `data/location-kitchen.rig` (kitchen BIM + commerce pilot).

```bash
cmake -S examples/example-locationPhone -B examples/example-locationPhone/build
cmake --build examples/example-locationPhone/build --target example-locationPhone
./examples/example-locationPhone/build/bin/example-locationPhone --smoke
```
""",
    )
    write(ex2 / "CMakeLists.txt", (ROOT / "examples" / "example-svgAnimator" / "CMakeLists.txt").read_text())
    deps = [
        "rigComponent",
        "rigSystems",
        "rigProject",
        "rigGui",
        "rigImGui",
        "rigRendering",
        "rigGL",
        "rigPlaceComponent",
        "rigBimComponent",
        "rigCommerceComponent",
        "rigSensorComponent",
        "rigSplatComponent",
        "rigCapture",
        "rigBle",
        "rigHttp",
        "rigFloorplan",
        "rigCabinet",
        "rigSplat",
        "rigTouch",
        "rigMobileUi",
    ]
    write(
        ex2 / "app.json",
        json.dumps(
            {
                "name": "example-locationPhone",
                "version": "0.1.0",
                "license": "MIT",
                "description": "Location kitchen pilot - capture, BLE verify, splat, order smoke.",
                "window": {"width": 800, "height": 600, "title": "example-locationPhone"},
                "dependencies": [
                    {"name": n, "url": f"https://github.com/rigkid/{n}.git", "ref": "main"} for n in deps
                ],
            },
            indent=2,
        )
        + "\n",
    )
    write(
        ex2 / "app.h",
        """#pragma once

#include "core/U_core.h"

class LocationPhoneApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float) override {}
	void draw() override {}

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

  private:
	bool runSmoke();

	bool m_smoke = false;
	bool m_smokeOk = false;
};
""",
    )
    write(
        ex2 / "main.cpp",
        """#include "core/RigKitEngine.h"
#include "app.h"

#include <memory>

int main(int argc, char* argv[]) {
	auto app = std::make_unique<LocationPhoneApp>();
	auto* raw = app.get();
	rigkit::RigKitEngine engine(std::move(app), {}, argc, argv);
	engine.run();
	return raw->smokeFailed() ? 1 : 0;
}
""",
    )
    write(
        ex2 / "app.cpp",
        """#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rigBimComponent/src/rigBimComponent.h"
#include "packs/rigBle/src/rigBle.h"
#include "packs/rigCabinet/src/rigCabinet.h"
#include "packs/rigCapture/src/rigCapture.h"
#include "packs/rigCommerceComponent/src/rigCommerceComponent.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigFloorplan/src/rigFloorplan.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigGui/src/rigGui.h"
#include "packs/rigHttp/src/rigHttp.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigMobileUi/src/rigMobileUi.h"
#include "packs/rigPlaceComponent/src/rigPlaceComponent.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigRendering/src/rigRendering.h"
#include "packs/rigSensorComponent/src/rigSensorComponent.h"
#include "packs/rigSplat/src/rigSplat.h"
#include "packs/rigSplatComponent/src/rigSplatComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "packs/rigTouch/src/rigTouch.h"

#include <fstream>
#include <spdlog/spdlog.h>

void LocationPhoneApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

bool LocationPhoneApp::runSmoke() {
	auto* packs = m_engine->getPackManager();
	auto capture = packs ? packs->getPack<rigkit::rigCapture>() : nullptr;
	auto ble = packs ? packs->getPack<rigkit::rigBle>() : nullptr;
	auto touch = packs ? packs->getPack<rigkit::rigTouch>() : nullptr;
	if (!capture || !ble || !touch) {
		spdlog::error("example-locationPhone smoke: missing pack");
		return false;
	}
	if (capture->available()) {
		spdlog::error("example-locationPhone smoke: capture should be unavailable on desktop");
		return false;
	}
	ble->client().injectReading(2.45f);
	float metres = 0.f;
	if (!ble->client().readMetres(metres) || metres < 2.4f) {
		spdlog::error("example-locationPhone smoke: BLE inject/read failed");
		return false;
	}
	rigkit::TouchContact finger{0, 120.f, 200.f};
	touch->injectContacts(&finger, 1);
	if (touch->frame().contactCount != 1) {
		spdlog::error("example-locationPhone smoke: touch inject failed");
		return false;
	}
	const std::string rigPath =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "location-kitchen.rig");
	std::ifstream check(rigPath);
	if (!check.good()) {
		spdlog::error("example-locationPhone smoke: missing {}", rigPath);
		return false;
	}
	spdlog::info(
		"example-locationPhone smoke: capture.available=false ble={:.2f}m touch ok fixture ok",
		metres);
	return true;
}

void LocationPhoneApp::setup() {
	spdlog::info("example-locationPhone - Pilot App 1");
	m_engine->setClearColor(0.06f, 0.07f, 0.09f, 1.f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigGui>();
	packs->registerPack<rigkit::rigRendering>();
	packs->registerPack<rigkit::rigGL>();
	packs->registerPack<rigkit::rigImGui>();
	packs->registerPack<rigkit::rigPlaceComponent>();
	packs->registerPack<rigkit::rigBimComponent>();
	packs->registerPack<rigkit::rigCommerceComponent>();
	packs->registerPack<rigkit::rigSensorComponent>();
	packs->registerPack<rigkit::rigSplatComponent>();
	packs->registerPack<rigkit::rigCapture>();
	packs->registerPack<rigkit::rigBle>();
	packs->registerPack<rigkit::rigHttp>();
	packs->registerPack<rigkit::rigFloorplan>();
	packs->registerPack<rigkit::rigCabinet>();
	packs->registerPack<rigkit::rigSplat>();
	packs->registerPack<rigkit::rigTouch>();
	packs->registerPack<rigkit::rigMobileUi>();
	packs->initAll();
	packs->setupAll();

	if (!m_smoke) {
		return;
	}
	m_smokeOk = runSmoke();
	if (m_smokeOk) {
		spdlog::info("example-locationPhone --smoke ok");
	} else {
		spdlog::error("example-locationPhone --smoke failed");
	}
	if (auto* win = m_engine->getWindow()) {
		glfwSetWindowShouldClose(win, GLFW_TRUE);
	}
}
""",
    )


def main() -> None:
    scaffold_rig_mobile_ui()
    scaffold_rig_capture()
    scaffold_rig_ble()
    scaffold_rig_http()
    scaffold_stub_code_pack(
        "rigFloorplan",
        "Floorplan helpers over rig.bim.* (capture export target).",
        ["rigBimComponent", "rigComponent"],
    )
    scaffold_stub_code_pack(
        "rigCabinet",
        "Cabinet placement helpers over commerce + BIM data.",
        ["rigCommerceComponent", "rigBimComponent", "rigComponent"],
    )
    scaffold_cmake_mobile()
    scaffold_examples()
    print("Phase 4/5 scaffold complete")


if __name__ == "__main__":
    main()
