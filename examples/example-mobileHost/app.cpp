#include "app.h"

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
