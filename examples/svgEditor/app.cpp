#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rigColorspace/src/rigColorspace.h"
#include "packs/rigComponent/src/CSpatialFrame.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigCompositor/src/rigCompositor.h"
#include "packs/rigDxf/src/DxfLoader.h"
#include "packs/rigDxf/src/rigDxf.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigImage/src/Image.h"
#include "packs/rigImage/src/rigImage.h"
#include "packs/rigPlotComponent/src/CImages.h"
#include "packs/rigPlotComponent/src/CImportOptions.h"
#include "packs/rigPlotComponent/src/CPaths.h"
#include "packs/rigPlotComponent/src/CVectorDoc.h"
#include "packs/rigPlotComponent/src/rigPlotComponent.h"
#include "packs/rigPlotter/src/VectorDoc.h"
#include "packs/rigPlotter/src/rigPlotter.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigRendering/src/rigRendering.h"
#include "packs/rigSvg/src/rigSvg.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "packs/rigTrace/src/Trace.h"
#include "packs/rigTrace/src/TraceStack.h"
#include "packs/rigTrace/src/rigTrace.h"
#include "packs/rigTraceUi/src/rigTraceUi.h"
#include "packs/rigVectorEditor/src/CPathEditSelection.h"
#include "packs/rigVectorEditor/src/rigVectorEditor.h"
#include "packs/rigVectorUi/src/VectorDocumentCommands.h"
#include "packs/rigVectorUi/src/VectorEditUndo.h"
#include "packs/rigVectorUi/src/rigVectorUi.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

namespace {

std::string tracePlateLayerName(const rigkit::trace::TracePlate& plate) {
	return rigkit::trace::plateInkName(plate);
}

} // namespace

void SvgEditorApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

void SvgEditorApp::setup() {
	spdlog::info("svgEditor - SVG editor shell (toolbar / artboard / layers)");
	m_engine->setClearColor(0.07f, 0.07f, 0.086f, 1.0f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}

	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigPlotComponent>();
	packs->registerPack<rigkit::rigColorspace>();
	packs->registerPack<rigkit::rigRendering>();
	packs->registerPack<rigkit::rigGL>();
	packs->registerPack<rigkit::rigCompositor>();
	packs->registerPack<rigkit::rigSvg>();
	packs->registerPack<rigkit::rigDxf>();
	packs->registerPack<rigkit::rigVectorEditor>();
	packs->registerPack<rigkit::rigImage>();
	packs->registerPack<rigkit::rigPlotter>();
	packs->registerPack<rigkit::rigImGui>();
	packs->registerPack<rigkit::rigVectorUi>();
	packs->registerPack<rigkit::rigTrace>();
	packs->registerPack<rigkit::rigTraceUi>();
	packs->initAll();
	packs->setupAll();

	m_mui = rigkit::rigImGui::mui(m_engine);
	m_document = packs->getPack<rigkit::rigProject>();
	m_plotter = packs->getPack<rigkit::rigPlotter>();
	m_traceUi = packs->getPack<rigkit::rigTraceUi>();
	if (m_mui) {
		if (!m_mui->loadWorkspace("Vector", false)) {
			spdlog::warn("svgEditor - Vector workspace missing; using session layout");
		}
	}
	if (auto vectorUi = packs->getPack<rigkit::rigVectorUi>()) {
		if (auto* cmd = vectorUi->documentCommands()) {
			cmd->registerPathLoader(".dxf",
									[](const std::string& path, rigkit::plot::ParsedPathDoc& out) {
										return rigkit::dxf::loadFile(path, out);
									});
		}
	}
	if (!m_document || !m_plotter) {
		spdlog::error("svgEditor - missing rigProject or rigPlotter after bootstrap");
		return;
	}
	if (m_traceUi && m_traceUi->panel()) {
		m_traceUi->panel()->setCommitHook([this](const rigkit::trace::TraceStack& stack) {
			if (!m_plotter || stack.empty()) {
				return;
			}
			rigkit::UndoStack* undo = m_mui ? m_mui->undoStack() : nullptr;
			auto* doc = &m_plotter->doc();
			rigkit::mutateDocGeometry(undo, doc, "Trace image", [&] {
				if (!m_traceApplied.empty()) {
					const auto layers = doc->layerEntities();
					std::vector<int> drop;
					for (unsigned int id : m_traceApplied) {
						const auto e = static_cast<entt::entity>(id);
						for (int i = 0; i < static_cast<int>(layers.size()); ++i) {
							if (layers[static_cast<size_t>(i)] == e) {
								drop.push_back(i);
								break;
							}
						}
					}
					std::sort(drop.begin(), drop.end());
					drop.erase(std::unique(drop.begin(), drop.end()), drop.end());
					for (int k = static_cast<int>(drop.size()) - 1; k >= 0; --k) {
						doc->removeLayer(drop[static_cast<size_t>(k)]);
					}
					m_traceApplied.clear();
				}
				for (const auto& plate : stack.plates) {
					if (plate.empty() || !plate.included) {
						continue;
					}
					auto e = doc->addLayer(tracePlateLayerName(plate));
					if (e == entt::null) {
						continue;
					}
					rigkit::trace::TraceStack one;
					one.plates.push_back(plate);
					rigkit::ecs::CPaths bag;
					rigkit::trace::flattenStack(one, bag);
					doc->ecs().registry().emplace_or_replace<rigkit::ecs::CPaths>(e, bag);
					doc->markPathsGpuDirty(e);
					m_traceApplied.push_back(static_cast<unsigned int>(e));
				}
			});
			doc->bumpViewEpoch();
		});
	}

	auto& doc = m_plotter->doc();
	// Page stays SVG Y-down (CSpatialFrame native2D mm).
	if (doc.docEntity() != entt::null) {
		doc.ecs().registry().emplace_or_replace<rigkit::ecs::CSpatialFrame>(
			doc.docEntity(), rigkit::ecs::CSpatialFrame::native2D("mm"));
	}
	auto& opts = doc.importOptions();
	opts.dxfOriginToPage = true;
	opts.dxfJoinConnected = true;
	opts.dxfPromoteFacetedCircles = true;
	opts.dxfPromoteFacetedArcs = true;
	opts.dxfImportText = true;
	opts.dxfImportDimensions = true;
	opts.dxfDimensionsOwnLayer = true;
	if (m_smoke) {
		// Assertions are written against the compact Letter/Blob document.
		const std::string demoPath =
			rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "demo.svg");
		if (doc.importFile(demoPath)) {
			doc.meta().name = "demo";
			doc.meta().workingSvgPath = demoPath;
			doc.ensureProjectEnvelope(documentPathHint());
			doc.bumpViewEpoch();
		} else {
			spdlog::warn("svgEditor - demo.svg missing; seeding Letter/Blob layers");
			seedDemoLayers();
			doc.meta().name = "demo";
			doc.ensureProjectEnvelope(documentPathHint());
			doc.bumpViewEpoch();
		}
		doc.pathEdit().layerIndex = 0;
		doc.pathEdit().selectOnly(0);
		m_smokeOk = runSmoke();
		if (!m_smokeOk) {
			spdlog::error("svgEditor --smoke failed");
		} else {
			spdlog::info("svgEditor --smoke ok");
		}
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}

	// Interactive launch stays empty until File > New... or Open...
	doc.closeSession();
}

void SvgEditorApp::update(float) {
	syncTraceSource();
}

void SvgEditorApp::clearTraceSource() {
	if (m_traceUi && m_traceUi->panel()) {
		m_traceUi->panel()->clearSource();
	}
	m_traceHref.clear();
	m_traceLayer = -1;
	m_traceImage = -1;
	m_traceX = 0.f;
	m_traceY = 0.f;
	m_traceW = 0.f;
	m_traceH = 0.f;
}

void SvgEditorApp::syncTraceSource() {
	if (!m_traceUi || !m_traceUi->panel() || !m_plotter) {
		return;
	}
	auto& doc = m_plotter->doc();
	auto& sel = doc.pathEdit();
	if (sel.imageIndex < 0 || sel.layerIndex < 0) {
		if (m_traceImage >= 0) {
			clearTraceSource();
		}
		return;
	}
	const auto layers = doc.layerEntities();
	if (sel.layerIndex >= static_cast<int>(layers.size())) {
		if (m_traceImage >= 0) {
			clearTraceSource();
		}
		return;
	}
	const auto e = layers[static_cast<size_t>(sel.layerIndex)];
	if (!doc.ecs().hasComponent<rigkit::ecs::CImages>(e)) {
		if (m_traceImage >= 0) {
			clearTraceSource();
		}
		return;
	}
	const auto& images = doc.ecs().getComponent<rigkit::ecs::CImages>(e);
	if (sel.imageIndex >= static_cast<int>(images.items.size())) {
		if (m_traceImage >= 0) {
			clearTraceSource();
		}
		return;
	}
	const auto& item = images.items[static_cast<size_t>(sel.imageIndex)];
	if (sel.layerIndex == m_traceLayer && sel.imageIndex == m_traceImage &&
		item.href == m_traceHref && std::abs(item.pos.x - m_traceX) < 0.01f &&
		std::abs(item.pos.y - m_traceY) < 0.01f && std::abs(item.size.x - m_traceW) < 0.01f &&
		std::abs(item.size.y - m_traceH) < 0.01f) {
		return;
	}

	const auto& meta = doc.meta();
	const std::string& base = !meta.workingSvgPath.empty() ? meta.workingSvgPath : meta.sourcePath;
	std::string baseDir;
	if (!base.empty()) {
		baseDir = std::filesystem::path(base).parent_path().string();
	}
	const std::string resolved = rigkit::image::resolvePath(item.href, baseDir);
	rigkit::pixel::Raster pixels;
	if (resolved.empty() || !rigkit::image::load(resolved, pixels) || pixels.width <= 0) {
		clearTraceSource();
		return;
	}
	m_traceUi->panel()->setSource(pixels, item.pos.x, item.pos.y, item.size.x, item.size.y);
	m_traceUi->panel()->setSourceLabel(item.href);
	m_traceLayer = sel.layerIndex;
	m_traceImage = sel.imageIndex;
	m_traceHref = item.href;
	m_traceX = item.pos.x;
	m_traceY = item.pos.y;
	m_traceW = item.size.x;
	m_traceH = item.size.y;
}

std::string SvgEditorApp::documentPathHint() const {
	return rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "demo");
}

void SvgEditorApp::onUiAttached() {
	m_mui = rigkit::rigImGui::mui(m_engine);
}
