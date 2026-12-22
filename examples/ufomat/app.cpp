#include "app.h"
#include "UfomatPanels.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "core/util/MSettings.h"
#include "ecs/MEcs.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigFont/src/rigFont.h"
#include "packs/rigFontComponent/src/rigFontComponent.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigPlotComponent/src/rigPlotComponent.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "packs/rigUfo/src/rigUfo.h"
#include "packs/rigVectorEditor/src/rigVectorEditor.h"
#include "CCode.h"
#include "CFontFaceSource.h"
#include "CFontGlyph.h"
#include "CFontLayer.h"
#include "CPath.h"
#include "CRelationship.h"
#include "CSelection.h"
#include "ContractImport.h"
#include "FontFind.h"
#include "FontShape.h"
#include "UfoIo.h"
#include "UfoRoundtrip.h"
#include "imgui_internal.h"

#include <cmath>
#include <filesystem>
#include <spdlog/spdlog.h>

namespace {

void clearSelection(rigkit::MEcs& ecs) {
	for (auto e : ecs.registry().view<rigkit::ecs::CSelection>()) {
		ecs.registry().get<rigkit::ecs::CSelection>(e).isSelected = false;
	}
}

} // namespace

UfomatApp::UfomatApp() {
	settings().appName = "ufomat";
}

void UfomatApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
	if (args.hasFlag("smoke-ttf")) {
		m_smoke = true;
		m_smokeTtf = true;
	}
}

void UfomatApp::registerPacks() {
	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack(std::make_shared<rigkit::rigComponent>());
	packs->registerPack(std::make_shared<rigkit::rigSystems>());
	packs->registerPack(std::make_shared<rigkit::rigProject>());
	packs->registerPack(std::make_shared<rigkit::rigFontComponent>());
	packs->registerPack(std::make_shared<rigkit::rigFont>());
	packs->registerPack(std::make_shared<rigkit::rigUfo>());
	packs->registerPack(std::make_shared<rigkit::rigPlotComponent>());
	packs->registerPack(std::make_shared<rigkit::rigVectorEditor>());
	packs->registerPack(std::make_shared<rigkit::rigImGui>());
	packs->initAll();
	packs->setupAll();
}

void UfomatApp::syncBoardFromFace() {
	auto* ecs = m_engine->getECSManager();
	float upm = 1000.f;
	float asc = 800.f;
	float desc = -200.f;
	if (ecs) {
		for (auto e : ecs->registry().view<rigkit::ecs::CFontFaceSource>()) {
			const auto& f = ecs->registry().get<rigkit::ecs::CFontFaceSource>(e);
			upm = f.unitsPerEm;
			asc = f.ascender;
			desc = f.descender;
			break;
		}
	}
	m_emRect = {0.f, desc, upm, asc};
}

void UfomatApp::selectGlyph(entt::entity glyph) {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	clearSelection(*ecs);
	m_glyph = glyph;
	m_face = entt::null;
	if (glyph != entt::null) {
		rigkit::ecs::CSelection sel;
		sel.isSelected = true;
		if (ecs->hasComponent<rigkit::ecs::CSelection>(glyph)) {
			ecs->getComponent<rigkit::ecs::CSelection>(glyph) = sel;
		} else {
			ecs->addComponent(glyph, sel);
		}
	}
	syncBoardFromFace();
}

void UfomatApp::selectFirstGlyph() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	if (m_layer == entt::null || !ecs->registry().valid(m_layer) ||
		!ecs->hasComponent<rigkit::ecs::CFontLayer>(m_layer)) {
		m_layer = entt::null;
		for (auto e : ecs->registry().view<rigkit::ecs::CFontLayer>()) {
			m_layer = e;
			if (ecs->registry().get<rigkit::ecs::CFontLayer>(e).role ==
				rigkit::ecs::CFontLayer::Foreground) {
				break;
			}
		}
	}
	for (auto e : ecs->registry().view<rigkit::ecs::CFontGlyph>()) {
		if (m_layer != entt::null &&
			(!ecs->hasComponent<rigkit::ecs::CRelationship>(e) ||
			 ecs->getComponent<rigkit::ecs::CRelationship>(e).parent != m_layer)) {
			continue;
		}
		selectGlyph(e);
		return;
	}
	m_glyph = entt::null;
	m_face = entt::null;
}

void UfomatApp::selectLayer(entt::entity layer) {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	m_layer = layer;
	std::string name;
	if (m_glyph != entt::null && ecs->registry().valid(m_glyph)) {
		name = rigkit::font::stableName(*ecs, m_glyph);
	}
	auto next = rigkit::font::findGlyphInLayer(*ecs, layer, name);
	if (next != entt::null) {
		selectGlyph(next);
	} else {
		m_glyph = entt::null;
		selectFirstGlyph();
	}
}

void UfomatApp::selectFace(entt::entity face) {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	clearSelection(*ecs);
	m_face = face;
	m_glyph = entt::null;
	if (face != entt::null) {
		rigkit::ecs::CSelection sel;
		sel.isSelected = true;
		if (ecs->hasComponent<rigkit::ecs::CSelection>(face)) {
			ecs->getComponent<rigkit::ecs::CSelection>(face) = sel;
		} else {
			ecs->addComponent(face, sel);
		}
	}
	syncBoardFromFace();
}

void UfomatApp::promptOpen() {
	auto* shell = m_engine ? rigkit::guiShell(*m_engine) : nullptr;
	if (!shell) {
		return;
	}
	shell->openFileDialog("Open UFO", {".ufoz", ".plist"}, [this](const std::string& path) {
		if (!path.empty()) {
			openUfo(path);
		}
	});
}

void UfomatApp::promptExportTtf() {
	auto* shell = m_engine ? rigkit::guiShell(*m_engine) : nullptr;
	if (!shell) {
		return;
	}
	shell->saveFileDialog("Export TTF", {".ttf"}, [this](const std::string& path) {
		if (path.empty()) {
			return;
		}
		auto* ecs = m_engine->getECSManager();
		if (!ecs) {
			return;
		}
		std::string err;
		if (!rigkit::ufo::exportTtf(*ecs, path, &err)) {
			spdlog::error("UFOMAT export TTF failed: {}", err);
			return;
		}
		spdlog::info("UFOMAT exported {}", path);
	});
}

entt::entity UfomatApp::ensureFeatures() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return entt::null;
	}
	for (auto e : ecs->registry().view<rigkit::ecs::CCode>()) {
		if (ecs->registry().get<rigkit::ecs::CCode>(e).language == "fea") {
			return e;
		}
	}
	auto fea = ecs->createEntity("features.fea");
	rigkit::ecs::CCode code;
	code.name = "features.fea";
	code.language = "fea";
	ecs->addComponent(fea, code);
	for (auto e : ecs->registry().view<rigkit::ecs::CFontFaceSource>()) {
		ecs->getComponent<rigkit::ecs::CFontFaceSource>(e).features = "features.fea";
		break;
	}
	return fea;
}

void UfomatApp::promptSave() {
	auto* shell = m_engine ? rigkit::guiShell(*m_engine) : nullptr;
	if (!shell) {
		return;
	}
	shell->saveFileDialog("Save UFO", {".ufo", ".ufoz"}, [this](const std::string& path) {
		if (!path.empty()) {
			saveUfo(path);
		}
	});
}

void UfomatApp::loadContractDemo() {
	auto* ecs = m_engine->getECSManager();
	auto* packs = m_engine->getPackManager();
	if (!ecs || !packs) {
		return;
	}
	auto doc = std::dynamic_pointer_cast<rigkit::rigProject>(packs->getPack("rigProject"));
	if (!doc) {
		return;
	}
	const std::string jsonPath =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "font-ufo.json");
	auto imported = rigkit::project::importContractFile(*ecs, jsonPath);
	if (!imported.ok) {
		spdlog::warn("UFOMAT - could not import {}", jsonPath);
		return;
	}
	rigkit::font::rewriteImportedRefs(*ecs, imported.entities);
	selectFirstGlyph();
}

void UfomatApp::openUfo(const std::string& path) {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	auto loaded = rigkit::ufo::loadUfo(*ecs, path);
	if (!loaded.ok) {
		spdlog::error("UFOMAT open failed: {}", loaded.error);
		return;
	}
	selectFirstGlyph();
	if (m_mui) {
		m_mui->noteRecentFile(path);
	} else if (auto* shell = m_engine ? rigkit::guiShell(*m_engine) : nullptr) {
		shell->commands().noteRecentFile(path);
	}
	spdlog::info("UFOMAT opened {}", path);
}

void UfomatApp::saveUfo(const std::string& path) {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	std::string err;
	if (!rigkit::ufo::saveUfo(*ecs, path, &err)) {
		spdlog::error("UFOMAT save failed: {}", err);
		return;
	}
	if (m_mui) {
		m_mui->noteRecentFile(path);
	} else if (auto* shell = m_engine ? rigkit::guiShell(*m_engine) : nullptr) {
		shell->commands().noteRecentFile(path);
	}
	spdlog::info("UFOMAT saved {}", path);
}

bool UfomatApp::runSmoke() {
	auto* ecs = m_engine->getECSManager();
	auto* packs = m_engine->getPackManager();
	if (!ecs || !packs) {
		return false;
	}
	auto doc = std::dynamic_pointer_cast<rigkit::rigProject>(packs->getPack("rigProject"));
	if (!doc) {
		return false;
	}
	const std::string jsonPath =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "font-ufo.json");
	const auto ufoDir = (std::filesystem::temp_directory_path() / "ufomat-smoke.ufo").string();
	std::string err;
	const bool ok = rigkit::ufo::roundtripFromContractJson(*ecs, jsonPath, ufoDir, &err);
	if (!ok) {
		spdlog::error("UFOMAT --smoke failed: {}", err);
		return false;
	}
	if (m_smokeTtf && !runTtfSmoke()) {
		return false;
	}
	if (!runVarSmoke()) {
		return false;
	}
	return true;
}

bool UfomatApp::runVarSmoke() {
	auto* ecs = m_engine->getECSManager();
	auto* packs = m_engine->getPackManager();
	if (!ecs || !packs) {
		return false;
	}
	auto doc = std::dynamic_pointer_cast<rigkit::rigProject>(packs->getPack("rigProject"));
	if (!doc) {
		return false;
	}
	const std::string jsonPath =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "font-var.json");
	auto imported = rigkit::project::importContractFile(*ecs, jsonPath);
	if (!imported.ok) {
		spdlog::error("UFOMAT --smoke var import failed: {}", imported.error);
		return false;
	}
	rigkit::font::rewriteImportedRefs(*ecs, imported.entities);
	auto glyph = rigkit::font::findNamed(*ecs, "I");
	if (glyph == entt::null) {
		spdlog::error("UFOMAT --smoke var: glyph I missing");
		return false;
	}
	rigkit::ecs::CPath path;
	float adv = 0.f;
	std::unordered_map<std::string, float> loc{{"wght", 900.f}};
	if (!rigkit::font::reconstructGlyph(*ecs, glyph, loc, path, adv) || path.commands.empty()) {
		spdlog::error("UFOMAT --smoke var: reconstruct failed");
		return false;
	}
	if (std::fabs(path.commands[0].p.x - 240.f) > 0.5f) {
		spdlog::error("UFOMAT --smoke var: expected I x=240 got {}", path.commands[0].p.x);
		return false;
	}
	spdlog::info("UFOMAT --smoke var ok");
	return true;
}

bool UfomatApp::runTtfSmoke() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return false;
	}
	if (!rigkit::ufo::fontmakeAvailable()) {
		spdlog::info("UFOMAT --smoke-ttf skipped (fontmake not on PATH)");
		return true;
	}
	const auto out = (std::filesystem::temp_directory_path() / "ufomat-smoke.ttf").string();
	std::string err;
	if (!rigkit::ufo::exportTtf(*ecs, out, &err)) {
		spdlog::error("UFOMAT --smoke-ttf failed: {}", err);
		return false;
	}
	spdlog::info("UFOMAT --smoke-ttf ok");
	return true;
}

void UfomatApp::setup() {
	spdlog::info("UFOMAT setup");
	m_engine->setClearColor(0.10f, 0.11f, 0.13f, 1.f);
	registerPacks();
	if (auto* settings = m_engine->getSettingsManager()) {
		settings->registerPreferences("ufomat.surface", "Glyph Surface", &m_surfacePrefs);
	}
	syncBoardFromFace();

	if (m_smoke) {
		m_smokeOk = runSmoke();
		if (m_smokeOk) {
			spdlog::info("UFOMAT --smoke ok");
		}
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}

	loadContractDemo();

	m_mui = rigkit::rigImGui::mui(m_engine);
	if (!m_mui) {
		return;
	}
	m_mui->setUndoStack(&m_undo);
	m_mui->registerFileAction("Open...", [this] { promptOpen(); }, "Ctrl+O");
	m_mui->registerFileAction("Save...", [this] { promptSave(); }, "Ctrl+S");
	m_mui->registerExportAction("TTF...", [this] { promptExportTtf(); });
	m_mui->setRecentFileOpenHandler([this](const std::string& path) {
		if (!path.empty()) {
			openUfo(path);
		}
	});
	m_mui->setActiveContext("font", 1);
	m_mui->addHostPanel(rigkit::HostPanel::Layers);
	ufomat::registerLayersSlot(*m_mui, this);
	if (auto* wm = m_mui->getWindowManager()) {
		ufomat::registerGlyphListPanel(*wm, this);
		ufomat::registerGlyphSurfacePanel(*wm, this);
		ufomat::registerKernPanel(*wm, this);
		ufomat::registerPreviewPanels(*wm, this);
		ufomat::registerFontInfoPanel(*wm, this);
		wm->showWindow("Glyphs");
		wm->showWindow("Glyph");
		wm->showWindow("Properties");
		wm->showWindow("Kern");
		wm->showWindow("Features");
		wm->showWindow("Preview");
		wm->showWindow("Font Info");
	}
	m_mui->setDockLayoutBuilder([this](ImGuiID dockspaceId) {
		if (!m_mui) {
			return;
		}
		ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
		if (!node) {
			return;
		}
		if (node->IsSplitNode()) {
			m_mui->setDockLayoutBuilder(nullptr);
			return;
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::DockBuilderRemoveNode(dockspaceId);
		ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);
		ImGuiID left = 0;
		ImGuiID rest = 0;
		ImGuiID center = 0;
		ImGuiID right = 0;
		ImGuiID bottom = 0;
		ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.18f, &left, &rest);
		ImGui::DockBuilderSplitNode(rest, ImGuiDir_Down, 0.32f, &bottom, &rest);
		ImGui::DockBuilderSplitNode(rest, ImGuiDir_Right, 0.28f, &right, &center);
		ImGuiID leftBottom = 0;
		ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.3f, &leftBottom, &left);
		ImGui::DockBuilderDockWindow("Glyphs", left);
		ImGui::DockBuilderDockWindow("Layers", leftBottom);
		ImGui::DockBuilderDockWindow("Glyph", center);
		ImGui::DockBuilderDockWindow("Properties", right);
		ImGui::DockBuilderDockWindow("Font Info", right);
		ImGui::DockBuilderDockWindow("Kern", bottom);
		ImGui::DockBuilderDockWindow("Features", bottom);
		ImGui::DockBuilderDockWindow("Preview", bottom);
		ImGui::DockBuilderFinish(dockspaceId);
		m_mui->setDockLayoutBuilder(nullptr);
	});
}

void UfomatApp::onUiAttached() {
	m_mui = rigkit::rigImGui::mui(m_engine);
}
