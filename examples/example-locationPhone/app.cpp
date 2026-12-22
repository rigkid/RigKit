#include "app.h"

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
