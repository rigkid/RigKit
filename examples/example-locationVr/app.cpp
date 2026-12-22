#include "app.h"

#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rig3D/src/rig3D.h"
#include "packs/rigBimComponent/src/rigBimComponent.h"
#include "packs/rigCabinet/src/rigCabinet.h"
#include "packs/rigCadComponent/src/rigCadComponent.h"
#include "packs/rigCommerceComponent/src/rigCommerceComponent.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigFloorplan/src/rigFloorplan.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigOpenXr/src/rigOpenXr.h"
#include "packs/rigPlaceComponent/src/rigPlaceComponent.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigRender3D/src/rigRender3D.h"
#include "packs/rigRendering/src/rigRendering.h"
#include "packs/rigSensorComponent/src/rigSensorComponent.h"
#include "packs/rigSplat/src/rigSplat.h"
#include "packs/rigSplatComponent/src/rigSplatComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "packs/rigVrComponent/src/rigVrComponent.h"
#include "packs/rigVulkan/src/rigVulkan.h"

#include <GLFW/glfw3.h>
#include <filesystem>
#include <spdlog/spdlog.h>

void LocationVrApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

void LocationVrApp::registerPacks() {
	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigPlaceComponent>();
	packs->registerPack<rigkit::rigBimComponent>();
	packs->registerPack<rigkit::rigCadComponent>();
	packs->registerPack<rigkit::rigCommerceComponent>();
	packs->registerPack<rigkit::rigVrComponent>();
	packs->registerPack<rigkit::rigSensorComponent>();
	packs->registerPack<rigkit::rigSplatComponent>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigRendering>();
	packs->registerPack<rigkit::rigGL>();
	packs->registerPack<rigkit::rigVulkan>();
	packs->registerPack<rigkit::rig3D>();
	packs->registerPack<rigkit::rigRender3D>();
	packs->registerPack<rigkit::rigOpenXr>();
	packs->registerPack<rigkit::rigSplat>();
	packs->registerPack<rigkit::rigFloorplan>();
	packs->registerPack<rigkit::rigCabinet>();
	packs->registerPack<rigkit::rigImGui>();
}

void LocationVrApp::tryLoadKitchenFixture() {
	const std::string path =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "location-kitchen.rig");
	if (!std::filesystem::is_regular_file(rigkit::appPaths::toPath(path))) {
		spdlog::warn("example-locationVr: no kitchen fixture at {}", path);
		return;
	}
	if (!m_project) {
		return;
	}
	m_project->requestLoad(path);
	m_loadRequested = true;
	spdlog::info("example-locationVr: loading {}", path);
}

void LocationVrApp::runSmokeAndClose() {
	auto* packs = m_engine->getPackManager();
	const auto openXr = packs ? packs->getPack<rigkit::rigOpenXr>() : nullptr;
	const auto vulkan = packs ? packs->getPack<rigkit::rigVulkan>() : nullptr;
	const bool xr = openXr && openXr->available();
	const bool vk = vulkan && vulkan->available();
	spdlog::info("example-locationVr --smoke: OpenXR available={}", xr);
	spdlog::info("example-locationVr --smoke: Vulkan available={}", vk);
	m_smokeOk = true;
	if (auto* win = m_engine->getWindow()) {
		glfwSetWindowShouldClose(win, GLFW_TRUE);
	}
}

void LocationVrApp::setup() {
	spdlog::info("example-locationVr - Location / VR preview");
	m_engine->setClearColor(0.12f, 0.14f, 0.16f, 1.f);
	settings().appName = "example-locationVr";

	registerPacks();
	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->initAll();
	packs->setupAll();

	m_project = packs->getPack<rigkit::rigProject>();
	tryLoadKitchenFixture();

	if (m_smoke) {
		runSmokeAndClose();
	}
}

void LocationVrApp::update(float dt) {
	IApp::update(dt);
	if (m_loadRequested && m_project) {
		m_loadRequested = false;
	}
}
