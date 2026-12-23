#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rigColibri/src/rigColibri.h"
#include "packs/rigColorspace/src/rigColorspace.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigGenImage/src/rigGenImage.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigLlama/src/rigLlama.h"
#include "packs/rigLlm/src/rigLlm.h"
#include "packs/rigLlmComponent/src/rigLlmComponent.h"
#include "packs/rigLlmUi/src/rigLlmUi.h"
#include "packs/rigPixel/src/rigPixel.h"
#include "packs/rigPixelComponent/src/rigPixelComponent.h"
#include "packs/rigPixelFx/src/rigPixelFx.h"
#include "packs/rigPlate/src/rigPlate.h"
#include "packs/rigPixelUi/src/rigPixelUi.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigPsd/src/rigPsd.h"
#include "packs/rigRendering/src/rigRendering.h"
#include "packs/rigStableDiffusion/src/rigStableDiffusion.h"
#include "packs/rigSystems/src/rigSystems.h"

#include <spdlog/spdlog.h>

void PixelEditorApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
	if (const auto recipe = args.getValue("recipe")) {
		m_recipePath = *recipe;
		m_batch = true;
	}
	if (const auto inDir = args.getValue("in")) {
		m_batchIn = *inDir;
		m_batch = true;
	}
	if (const auto outDir = args.getValue("out")) {
		m_batchOut = *outDir;
		m_batch = true;
	}
}

void PixelEditorApp::setup() {
	spdlog::info("example-pixelEditor - pixel layers, paint, PSD");
	m_engine->setClearColor(0.08f, 0.08f, 0.09f, 1.0f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigColorspace>();
	packs->registerPack<rigkit::rigPsd>();
	packs->registerPack<rigkit::rigPixelComponent>();
	packs->registerPack<rigkit::rigRendering>();
	packs->registerPack<rigkit::rigGL>();
	packs->registerPack<rigkit::rigPixelFx>();
	packs->registerPack<rigkit::rigPlate>();
	packs->registerPack<rigkit::rigPixel>();
	packs->registerPack<rigkit::rigImGui>();
	packs->registerPack<rigkit::rigGenImage>();
	packs->registerPack<rigkit::rigStableDiffusion>();
	packs->registerPack<rigkit::rigLlmComponent>();
	packs->registerPack<rigkit::rigLlm>();
	packs->registerPack<rigkit::rigLlama>();
	packs->registerPack<rigkit::rigColibri>();
	packs->registerPack<rigkit::rigLlmUi>();
	packs->registerPack<rigkit::rigPixelUi>();
	packs->initAll();
	packs->setupAll();

	m_plotter = packs->getPack<rigkit::rigPixel>();
	m_uiPack = packs->getPack<rigkit::rigPixelUi>();
	m_document = packs->getPack<rigkit::rigProject>();
	m_gen = packs->getPack<rigkit::rigGenImage>();
	m_colibri = packs->getPack<rigkit::rigColibri>();
	m_llm = packs->getPack<rigkit::rigLlm>();
	if (!m_plotter || !m_document) {
		spdlog::error("example-pixelEditor - missing rigPixel or rigProject");
		return;
	}

	registerGenerateTool();

	m_mui = rigkit::rigImGui::mui(m_engine);
	if (m_mui) {
		m_mui->loadWorkspace("Pixel", false);
	}

	if (auto uiPack = packs->getPack<rigkit::rigPixelUi>()) {
		uiPack->resyncFromDoc();
	}

	if (m_smoke) {
		seedSmokeDocument();
		m_smokeOk = runSmoke();
		if (!m_smokeOk) {
			spdlog::error("example-pixelEditor --smoke failed");
		} else {
			spdlog::info("example-pixelEditor --smoke ok");
		}
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}

	if (m_batch) {
		m_batchOk = runBatch();
		if (!m_batchOk) {
			spdlog::error("example-pixelEditor --recipe batch failed");
		} else {
			spdlog::info("example-pixelEditor --recipe batch ok");
		}
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}

	// Interactive start has no document window. File New / Open / Open Recent
	// creates the first world. Demo content is a smoke fixture only.
}

void PixelEditorApp::onUiAttached() {
	m_mui = rigkit::rigImGui::mui(m_engine);
}
