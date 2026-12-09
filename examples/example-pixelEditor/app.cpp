#include "app.h"

#include "rendering/U_gladGlfw.h"
#include "core/IMui.h"
#include "core/RigKitEngine.h"
#include "core/json.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "ecs/MEcs.h"
#include "packs/rigColibri/src/rigColibri.h"
#include "packs/rigColorspace/src/ColorProfiles.h"
#include "packs/rigColorspace/src/rigColorspace.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigGL/src/rigGL.h"
#include "packs/rigGenImage/src/GenImageModels.h"
#include "packs/rigGenImage/src/GenImageRequest.h"
#include "packs/rigGenImage/src/GenImageService.h"
#include "packs/rigGenImage/src/rigGenImage.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigLlama/src/rigLlama.h"
#include "packs/rigLlm/src/LlmChat.h"
#include "packs/rigLlm/src/rigLlm.h"
#include "packs/rigLlmComponent/src/rigLlmComponent.h"
#include "packs/rigLlmUi/src/rigLlmUi.h"
#include "packs/rigPixel/src/rigPixel.h"
#include "packs/rigPixelComponent/src/rigPixelComponent.h"
#include "packs/rigPixelFx/src/rigPixelFx.h"
#include "packs/rigPixelUi/src/rigPixelUi.h"
#include "packs/rigProject/src/Rigz.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigPsd/src/rigPsd.h"
#include "packs/rigRendering/src/rigRendering.h"
#include "packs/rigStableDiffusion/src/rigStableDiffusion.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "CAssetRef.h"
#include "CCurve.h"
#include "CPixelAdjustment.h"
#include "CPixelBrush.h"
#include "CPixelLayer.h"
#include "CPixelLayerEffects.h"
#include "PixelDoc.h"
#include "PixelEffectIds.h"
#include "PixelEffectOptions.h"
#include "PixelUi.h"
#include "RasterIO.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <spdlog/spdlog.h>
#include <string>
#include <utility>
#include <vector>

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

void PixelEditorApp::registerGenerateTool() {
	if ((!m_colibri && !m_llm) || !m_gen) {
		return;
	}
	rigkit::LlmToolDef tool;
	tool.name = "generate_image";
	tool.description =
		"Generate or edit an image. mode: 0=text-to-image, 1=image-to-image from the current "
		"composite, 2=inpaint using the active selection as mask. backend: optional id; leave "
		"empty for the automatic pick (a working local engine first, then the Hugging Face "
		"cloud, which needs HF_TOKEN and costs money). model: optional; empty = the backend's "
		"default. Result lands as a new overlay layer when ready.";
	tool.needsConfirm = true;
	tool.parameters = {
		{"type", "object"},
		{"properties",
		 {{"prompt", {{"type", "string"}}},
		  {"mode", {{"type", "integer"}, {"description", "0 text, 1 img2img, 2 inpaint"}}},
		  {"backend", {{"type", "string"}}},
		  {"model", {{"type", "string"}}},
		  {"width", {{"type", "integer"}}},
		  {"height", {{"type", "integer"}}},
		  {"steps", {{"type", "integer"}}},
		  {"seed", {{"type", "integer"}}},
		  {"strength", {{"type", "number"}}}}},
		{"required", rigkit::json::array({"prompt"})}};
	tool.fn = [this](rigkit::MEcs&, const rigkit::json& args, std::string& err) -> std::string {
		if (!m_gen) {
			err = "rigGenImage missing";
			return {};
		}
		auto& svc = m_gen->service();
		const std::string backendId = args.value("backend", "");
		rigkit::IGenImageBackend* backend =
			backendId.empty() ? svc.activeBackend() : svc.backend(backendId);
		if (!backend) {
			err = backendId.empty() ? "no image backend registered"
									: "unknown backend '" + backendId + "'";
			return {};
		}
		const rigkit::GenImageBackendStatus status = backend->status();
		if (!status.available) {
			err = status.label + " unavailable: " + status.unavailableReason;
			return {};
		}
		rigkit::GenImageRequest req;
		req.backendId = backend->id();
		req.prompt = args.value("prompt", "");
		if (req.prompt.empty()) {
			err = "prompt required";
			return {};
		}
		const int modeInt = args.value("mode", 0);
		req.mode = static_cast<rigkit::GenImageMode>(std::clamp(modeInt, 0, 2));
		if (!backend->supportsMode(req.mode)) {
			err = status.label + " does not support this mode";
			return {};
		}
		req.model = args.value("model", "");
		req.width = args.value("width", svc.prefs().width);
		req.height = args.value("height", svc.prefs().height);
		req.steps = args.value("steps", svc.prefs().steps);
		req.seed = args.value("seed", static_cast<int64_t>(-1));
		req.strength = args.value("strength", svc.prefs().strength);
		const auto* cap = rigkit::genImageCapability(req.mode);

		auto encodePresent = [&](std::vector<uint8_t>& out, int& w, int& h) -> bool {
			if (!m_plotter) {
				return false;
			}
			auto& doc = m_plotter->doc();
			(void)doc.render();
			const uint8_t* rgba = nullptr;
			if (!doc.getPresentRgba(rgba, w, h) || !rgba) {
				return false;
			}
			namespace fs = std::filesystem;
			const std::string dir = AppPaths::joinPath(AppPaths::getUserDataDir(), "genimage");
			std::error_code ec;
			fs::create_directories(dir, ec);
			const std::string tmp = AppPaths::joinPath(dir, "_tool_src.png");
			if (!rigkit::pixel::writePngFile(tmp, w, h, rgba)) {
				return false;
			}
			std::ifstream in(tmp, std::ios::binary);
			if (!in) {
				return false;
			}
			out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
			fs::remove(tmp, ec);
			return !out.empty();
		};

		if (cap->needsSource) {
			int w = 0;
			int h = 0;
			if (!encodePresent(req.sourcePng, w, h)) {
				err = "could not capture document composite (open a document first)";
				return {};
			}
			req.width = w;
			req.height = h;
		}
		if (cap->needsMask) {
			if (!m_plotter || !m_plotter->doc().selectionActive()) {
				err = "inpaint needs an active selection";
				return {};
			}
			int mw = 0;
			int mh = 0;
			const uint8_t* mask = m_plotter->doc().selectionClipMask(mw, mh);
			if (!mask || mw <= 0 || mh <= 0) {
				err = "empty selection mask";
				return {};
			}
			std::vector<uint8_t> rgba(static_cast<size_t>(mw) * static_cast<size_t>(mh) * 4u);
			for (int i = 0; i < mw * mh; ++i) {
				const uint8_t v = mask[i] ? 255 : 0;
				rgba[static_cast<size_t>(i) * 4u + 0] = v;
				rgba[static_cast<size_t>(i) * 4u + 1] = v;
				rgba[static_cast<size_t>(i) * 4u + 2] = v;
				rgba[static_cast<size_t>(i) * 4u + 3] = 255;
			}
			namespace fs = std::filesystem;
			const std::string dir = AppPaths::joinPath(AppPaths::getUserDataDir(), "genimage");
			std::error_code ec;
			fs::create_directories(dir, ec);
			const std::string tmp = AppPaths::joinPath(dir, "_tool_mask.png");
			if (!rigkit::pixel::writePngFile(tmp, mw, mh, rgba.data())) {
				err = "mask encode failed";
				return {};
			}
			std::ifstream in(tmp, std::ios::binary);
			req.maskPng.assign(std::istreambuf_iterator<char>(in),
							   std::istreambuf_iterator<char>());
			fs::remove(tmp, ec);
			if (req.maskPng.empty()) {
				err = "mask read failed";
				return {};
			}
		}

		if (!svc.submit(std::move(req))) {
			err = svc.statusText();
			return {};
		}
		return "started - watch the Generate panel; result lands as an overlay layer";
	};
	// Same tool on both chats: the Colibri panel and the shared rigLlm agent (llama.cpp or
	// Colibri).
	if (m_colibri) {
		m_colibri->addTool(tool);
	}
	if (m_llm) {
		m_llm->chat().addTool(std::move(tool));
	}
	spdlog::info("example-pixelEditor - generate_image tool registered");
}

void PixelEditorApp::seedSmokeDocument() {
	if (!m_plotter) {
		return;
	}
	auto& doc = m_plotter->doc();
	doc.ensureScene();
	doc.canvas().width = 320;
	doc.canvas().height = 240;
	doc.ensureDefaultBrushes();
	const auto paint = doc.addOverlayLayer("Paint");
	rigkit::ecs::CPixelBrush brush = doc.brushes().current();
	brush.size = 28.f;
	brush.r = 0.85f;
	brush.g = 0.2f;
	brush.b = 0.15f;
	doc.paintStroke(paint, 40.f, 40.f, 200.f, 160.f, brush);
	doc.composite().enabled = true;
	doc.canvas().needsRender = true;
	doc.render();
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

bool PixelEditorApp::runSmoke() {
	if (!m_plotter || !m_document) {
		return false;
	}
	auto& doc = m_plotter->doc();
	if (doc.layerEntities().size() < 2) {
		spdlog::error("pixelEditor smoke: expected Plot + Paint layers");
		return false;
	}
	{
		entt::entity paint = entt::null;
		for (auto e : doc.layerEntities()) {
			if (doc.ecs().hasComponent<rigkit::ecs::CPixelLayer>(e) &&
				doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(e).name == "Paint") {
				paint = e;
			}
		}
		auto brush = doc.brushes().current();
		if (paint == entt::null || !doc.paintDab(paint, 80.f, 60.f, brush) || !doc.recomposite()) {
			spdlog::error("pixelEditor smoke: GPU paint/recomposite failed");
			return false;
		}
		doc.syncPaintLayer(paint);
		{
			// Fill must affect the present the same way Opacity does (GPU uniform path).
			auto& L = doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(paint);
			const float savedFill = L.fillOpacity;
			const float savedOp = L.opacity;
			const uint8_t* rgba = nullptr;
			int pw = 0, ph = 0;
			auto sample = [&](int x, int y) -> std::array<uint8_t, 4> {
				if (!rgba || x < 0 || y < 0 || x >= pw || y >= ph) {
					return {0, 0, 0, 0};
				}
				const uint8_t* p = rgba + (static_cast<size_t>(y) * pw + x) * 4;
				return {p[0], p[1], p[2], p[3]};
			};
			L.fillOpacity = 1.f;
			L.opacity = 1.f;
			doc.bumpLayerContent(paint);
			if (!doc.render() || !doc.getPresentRgba(rgba, pw, ph)) {
				spdlog::error("pixelEditor smoke: Fill baseline present failed");
				return false;
			}
			const auto full = sample(80, 60);
			L.fillOpacity = 0.f;
			doc.bumpLayerContent(paint);
			if (!doc.render() || !doc.getPresentRgba(rgba, pw, ph)) {
				spdlog::error("pixelEditor smoke: Fill=0 present failed");
				return false;
			}
			const auto emptyFill = sample(80, 60);
			L.fillOpacity = 1.f;
			L.opacity = 0.f;
			doc.bumpLayerContent(paint);
			if (!doc.render() || !doc.getPresentRgba(rgba, pw, ph)) {
				spdlog::error("pixelEditor smoke: Opacity=0 present failed");
				return false;
			}
			const auto emptyOp = sample(80, 60);
			L.fillOpacity = savedFill;
			L.opacity = savedOp;
			doc.bumpLayerContent(paint);
			(void)doc.render();
			// Full paint must differ from both zero-fill and zero-opacity presents.
			const bool fillWorked = full != emptyFill && emptyFill == emptyOp &&
									(full[0] != emptyFill[0] || full[1] != emptyFill[1] ||
									 full[2] != emptyFill[2] || full[3] != emptyFill[3]);
			if (!fillWorked) {
				spdlog::error("pixelEditor smoke: Fill does not affect present "
							  "(full={},{},{},{} zeroFill={},{},{},{} zeroOp={},{},{},{})",
							  full[0], full[1], full[2], full[3], emptyFill[0], emptyFill[1],
							  emptyFill[2], emptyFill[3], emptyOp[0], emptyOp[1], emptyOp[2],
							  emptyOp[3]);
				return false;
			}
			spdlog::info("pixelEditor smoke: Fill + Opacity present ok");
		}
		{
			// Clip-to-below: opaque solid base + clipped paint above must differ from unclipped.
			const auto base = doc.addSolidLayer("ClipBase");
			auto& B = doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(base);
			// Zero coverage base: clipped paint must vanish; unclipped paint stays.
			B.solidR = B.solidG = B.solidB = 0.f;
			B.solidA = 0.f;
			B.opacity = 1.f;
			doc.bumpLayerContent(base);
			auto& P = doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(paint);
			P.clipTo = rigkit::ecs::kPixelLayerNoParent;
			P.opacity = 1.f;
			P.fillOpacity = 1.f;
			doc.bumpLayerContent(paint);
			doc.relocateLayer(paint, entt::null, entt::null);
			doc.relocateLayer(base, entt::null, paint);
			const uint8_t* rgba = nullptr;
			int pw = 0, ph = 0;
			if (!doc.render() || !doc.getPresentRgba(rgba, pw, ph)) {
				spdlog::error("pixelEditor smoke: clip baseline present failed");
				return false;
			}
			auto sample = [&](int x, int y) -> std::array<uint8_t, 4> {
				const uint8_t* p = rgba + (static_cast<size_t>(y) * pw + x) * 4;
				return {p[0], p[1], p[2], p[3]};
			};
			const auto open = sample(80, 60);
			P.clipTo = static_cast<uint32_t>(base);
			doc.bumpLayerContent(paint);
			if (!doc.render() || !doc.getPresentRgba(rgba, pw, ph)) {
				spdlog::error("pixelEditor smoke: clip present failed");
				return false;
			}
			const auto clipped = sample(80, 60);
			P.clipTo = rigkit::ecs::kPixelLayerNoParent;
			doc.bumpLayerContent(paint);
			(void)doc.render();
			if (open == clipped) {
				spdlog::error("pixelEditor smoke: clipTo did not change present");
				return false;
			}
			const size_t beforeDup = doc.layerEntities().size();
			const auto copy = doc.duplicateLayer(paint);
			if (copy == entt::null || doc.layerEntities().size() != beforeDup + 1) {
				spdlog::error("pixelEditor smoke: duplicateLayer failed");
				return false;
			}
			const auto& CL = doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(copy);
			if (CL.name.find("copy") == std::string::npos) {
				spdlog::error("pixelEditor smoke: duplicate name missing 'copy' ({})", CL.name);
				return false;
			}
			spdlog::info("pixelEditor smoke: clip + duplicate ok");
		}
		rigkit::PixelDoc::RasterPatch undoBefore;
		rigkit::PixelDoc::RasterPatch undoAfter;
		doc.beginPaintCapture(paint);
		const bool dabOk = doc.paintDab(paint, 290.f, 30.f, brush);
		const bool capOk = doc.endPaintCapture(undoBefore, undoAfter);
		if (!dabOk || !capOk || undoBefore.empty() || undoBefore.rgba == undoAfter.rgba) {
			spdlog::error("pixelEditor smoke: raster undo capture failed dab={} cap={} empty={} "
						  "same={} rect={}x{}",
						  dabOk, capOk, undoBefore.empty(), undoBefore.rgba == undoAfter.rgba,
						  undoBefore.w, undoBefore.h);
			return false;
		}
		doc.applyRasterPatch(undoBefore);
		const auto& raster = doc.ecs().getComponent<rigkit::ecs::CPixelLayerRaster>(paint);
		const uint8_t* px =
			raster.rgba.data() + (static_cast<size_t>(undoBefore.y) * raster.w + undoBefore.x) * 4;
		if (px[0] != undoBefore.rgba[0] || px[3] != undoBefore.rgba[3] || !doc.render()) {
			spdlog::error("pixelEditor smoke: raster undo apply failed");
			return false;
		}
		{
			// Eraser: paint then erase the same spot; alpha must go back to 0.
			auto& raster = doc.ecs().getComponent<rigkit::ecs::CPixelLayerRaster>(paint);
			auto alphaAt = [&raster](int x, int y) {
				return raster.rgba[(static_cast<size_t>(y) * raster.w + x) * 4 + 3];
			};
			doc.paintDab(paint, 100.f, 200.f, brush);
			doc.syncPaintLayer(paint);
			const int painted = alphaAt(100, 200);
			doc.paintDab(paint, 100.f, 200.f, brush, true);
			doc.syncPaintLayer(paint);
			if (painted == 0 || alphaAt(100, 200) != 0) {
				spdlog::error("pixelEditor smoke: eraser failed");
				return false;
			}
			// Tip: a real PNG tip paints; a missing tip falls back to round.
			const std::string tipDir = AppPaths::joinPath(AppPaths::getDataDir(), "export");
			std::filesystem::create_directories(tipDir);
			const std::string tipPath = AppPaths::joinPath(tipDir, "tip.png");
			auto tipBrush = brush;
			tipBrush.tipPath = tipPath;
			if (!doc.exportFile(tipPath) || !doc.paintDab(paint, 250.f, 200.f, tipBrush)) {
				spdlog::error("pixelEditor smoke: tip dab failed");
				return false;
			}
			doc.syncPaintLayer(paint);
			if (alphaAt(250, 200) == 0) {
				spdlog::error("pixelEditor smoke: tip dab painted nothing");
				return false;
			}
			tipBrush.tipPath = "does-not-exist.png";
			if (!doc.paintDab(paint, 200.f, 200.f, tipBrush)) {
				spdlog::error("pixelEditor smoke: missing tip must fall back to round");
				return false;
			}
			doc.syncPaintLayer(paint);
		}
		{
			entt::entity plot = entt::null;
			for (auto e : doc.layerEntities()) {
				if (doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(e).kind ==
					rigkit::ecs::PixelLayerKind::Plot) {
					plot = e;
				}
			}
			auto tiny = brush;
			tiny.size = 4.f;
			if (plot == entt::null || doc.nudgeLayerContent(plot, 4, 0) ||
				!doc.paintDab(paint, 16.f, 230.f, tiny)) {
				spdlog::error("pixelEditor smoke: layer nudge setup failed");
				return false;
			}
			doc.syncPaintLayer(paint);
			const auto& nudged = doc.ecs().getComponent<rigkit::ecs::CPixelLayerRaster>(paint);
			auto alphaAt = [&nudged](int x, int y) {
				return nudged.rgba[(static_cast<size_t>(y) * nudged.w + x) * 4 + 3];
			};
			int hx = -1;
			int hy = -1;
			uint8_t ha = 0;
			for (int y = 226; y <= 234; ++y) {
				for (int x = 10; x <= 22; ++x) {
					const uint8_t a = alphaAt(x, y);
					if (a > ha) {
						ha = a;
						hx = x;
						hy = y;
					}
				}
			}
			if (ha == 0 || !doc.nudgeLayerContent(paint, 40, 0) || alphaAt(hx, hy) != 0 ||
				alphaAt(hx + 40, hy) != ha) {
				spdlog::error("pixelEditor smoke: layer nudge failed");
				return false;
			}
		}
		{
			doc.brushes().background = {0.1f, 0.2f, 0.9f, 1.f};
			if (!doc.fillGradient(paint, 0, 0.f, 0.f, 319.f, 0.f, 0.9f, 0.1f, 0.1f, 1.f, 0.1f, 0.2f,
								  0.9f, 1.f)) {
				spdlog::error("pixelEditor smoke: linear gradient fill failed");
				return false;
			}
			doc.syncPaintLayer(paint);
			const auto& gR = doc.ecs().getComponent<rigkit::ecs::CPixelLayerRaster>(paint);
			const uint8_t* left = gR.rgba.data();
			const uint8_t* right = gR.rgba.data() + (319u * 4u);
			if (left[0] < 200 || right[2] < 200) {
				spdlog::error(
					"pixelEditor smoke: gradient ends look wrong L=({},{},{}) R=({},{},{})",
					left[0], left[1], left[2], right[0], right[1], right[2]);
				return false;
			}
			if (!doc.strokeLine(paint, 10.f, 10.f, 100.f, 80.f, 0.f, 1.f, 0.f, 1.f, 4.f) ||
				!doc.strokeRect(paint, 120.f, 20.f, 180.f, 70.f, 1.f, 1.f, 0.f, 1.f, 3.f) ||
				!doc.strokeEllipse(paint, 200.f, 20.f, 280.f, 90.f, 0.f, 1.f, 1.f, 1.f, 3.f)) {
				spdlog::error("pixelEditor smoke: shape strokes failed");
				return false;
			}
			doc.syncPaintLayer(paint);
		}
		auto cropBefore = doc.captureCropState();
		if (!doc.cropCanvas(10, 10, 160, 120) || doc.canvas().width != 160 ||
			doc.canvas().height != 120 || !doc.render()) {
			spdlog::error("pixelEditor smoke: crop failed");
			return false;
		}
		doc.restoreCropState(cropBefore);
		if (doc.canvas().width != 320 || doc.canvas().height != 240 || !doc.render() ||
			!doc.cropCanvas(10, 10, 160, 120) || !doc.render()) {
			spdlog::error("pixelEditor smoke: crop undo restore failed");
			return false;
		}
		if (!doc.scaleCanvas(80, 60) || doc.canvas().width != 80 || doc.canvas().height != 60 ||
			!doc.render()) {
			spdlog::error("pixelEditor smoke: image scale failed");
			return false;
		}
		{
			const auto& scaled = doc.ecs().getComponent<rigkit::ecs::CPixelLayerRaster>(paint);
			if (scaled.w != 80 || scaled.h != 60) {
				spdlog::error("pixelEditor smoke: image scale left layer at {}x{}", scaled.w,
							  scaled.h);
				return false;
			}
		}
		if (!doc.scaleCanvas(160, 120) || !doc.render()) {
			spdlog::error("pixelEditor smoke: image scale back failed");
			return false;
		}
		{
			// Undo snapshot round-trip (not multi-doc - that uses exchangeDocument).
			doc.paintDab(paint, 80.f, 60.f, brush);
			doc.syncPaintLayer(paint);
			rigkit::PixelDoc::ProjectState snap;
			doc.captureProject(snap);
			if (!doc.restoreProject(snap)) {
				spdlog::error("pixelEditor smoke: project restore failed");
				return false;
			}
		}
	}
	const std::string exportDir = AppPaths::joinPath(AppPaths::getDataDir(), "export");
	std::filesystem::create_directories(exportDir);
	const std::string png = AppPaths::joinPath(exportDir, "smoke.png");
	if (!doc.exportFile(png) || !std::filesystem::exists(png)) {
		spdlog::error("pixelEditor smoke: PNG export failed");
		return false;
	}
	// PSD before .rig: paint rasters live in memory / GPU, not in the project envelope.
	const std::string psd = AppPaths::joinPath(exportDir, "smoke.psd");
	if (!doc.exportFile(psd) || !std::filesystem::exists(psd)) {
		spdlog::error("pixelEditor smoke: PSD write failed");
		return false;
	}
	if (!doc.importFile(psd)) {
		spdlog::error("pixelEditor smoke: PSD read failed");
		return false;
	}
	bool foundPaint = false;
	for (auto e : doc.layerEntities()) {
		if (doc.ecs().hasComponent<rigkit::ecs::CPixelLayer>(e) &&
			doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(e).name == "Paint") {
			foundPaint = true;
		}
	}
	if (!foundPaint) {
		spdlog::error("pixelEditor smoke: Paint layer missing after PSD load");
		return false;
	}
	{
		// CMYK PSD format round-trip (no ICC): C,M,Y,K bytes + mode 4.
		doc.canvas().colorMode = static_cast<int>(rigkit::ecs::PixelColorMode::CMYK);
		entt::entity cmykPaint = entt::null;
		for (auto e : doc.layerEntities()) {
			if (doc.ecs().hasComponent<rigkit::ecs::CPixelLayer>(e) &&
				doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(e).name == "Paint") {
				cmykPaint = e;
				break;
			}
		}
		if (cmykPaint == entt::null) {
			spdlog::error("pixelEditor smoke: no Paint for CMYK PSD");
			return false;
		}
		auto& cR = doc.ecs().hasComponent<rigkit::ecs::CPixelLayerRaster>(cmykPaint)
					   ? doc.ecs().getComponent<rigkit::ecs::CPixelLayerRaster>(cmykPaint)
					   : doc.ecs().addComponent<rigkit::ecs::CPixelLayerRaster>(cmykPaint, {});
		cR.resize(doc.canvas().width, doc.canvas().height, rigkit::ecs::PixelRasterFormat::CMYK8);
		cR.rgba[0] = 10;
		cR.rgba[1] = 20;
		cR.rgba[2] = 30;
		cR.rgba[3] = 40;
		++doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(cmykPaint).contentVersion;
		const std::string cmykPsd = AppPaths::joinPath(exportDir, "smoke_cmyk.psd");
		if (!doc.exportFile(cmykPsd) || !std::filesystem::exists(cmykPsd)) {
			spdlog::error("pixelEditor smoke: CMYK PSD write failed");
			return false;
		}
		if (!doc.importFile(cmykPsd) || !doc.canvas().isCmyk()) {
			spdlog::error("pixelEditor smoke: CMYK PSD read failed mode={}",
						  doc.canvas().colorMode);
			return false;
		}
		bool inkOk = false;
		for (auto e : doc.layerEntities()) {
			if (!doc.ecs().hasComponent<rigkit::ecs::CPixelLayer>(e) ||
				doc.ecs().getComponent<rigkit::ecs::CPixelLayer>(e).name != "Paint" ||
				!doc.ecs().hasComponent<rigkit::ecs::CPixelLayerRaster>(e)) {
				continue;
			}
			const auto& R = doc.ecs().getComponent<rigkit::ecs::CPixelLayerRaster>(e);
			if (!R.isCmyk() || R.empty()) {
				continue;
			}
			inkOk = R.rgba[0] == 10 && R.rgba[1] == 20 && R.rgba[2] == 30 && R.rgba[3] == 40;
			break;
		}
		if (!inkOk) {
			spdlog::error("pixelEditor smoke: CMYK PSD ink round-trip mismatch");
			return false;
		}
		spdlog::info("pixelEditor smoke: CMYK PSD ok");
		doc.canvas().colorMode = static_cast<int>(rigkit::ecs::PixelColorMode::RGB);
	}
	const std::string rigPath = AppPaths::joinPath(exportDir, "smoke.rig");
	doc.ensureProjectEnvelope(rigPath);
	if (!doc.saveProject(*m_document, rigPath) || !doc.loadProject(*m_document, rigPath)) {
		spdlog::error("pixelEditor smoke: .rig round-trip failed");
		return false;
	}
	// File > New / Open create parallel EcsDocument worlds via the UI.
	if (!m_uiPack || !m_uiPack->ui()) {
		spdlog::error("pixelEditor smoke: no PixelUi for New/Open");
		return false;
	}
	auto* ui = m_uiPack->ui();
	// No starter session. File New adopts the smoke seed and replaces it with a
	// blank; Open parks that and adds the image document.
	spdlog::info("pixelEditor smoke: File New...");
	if (!ui->newDocument()) {
		spdlog::error("pixelEditor smoke: File New failed");
		return false;
	}
	{
		auto& live = m_plotter->doc();
		if (live.canvas().title != "Untitled" || live.canvas().width != 640 ||
			live.canvas().height != 480 || !live.projectPath().empty() || !live.render()) {
			spdlog::error(
				"pixelEditor smoke: File New not a factory blank title='{}' {}x{} path='{}'",
				live.canvas().title, live.canvas().width, live.canvas().height, live.projectPath());
			return false;
		}
	}
	spdlog::info("pixelEditor smoke: File Open image...");
	if (!ui->openImageAsDocument(png)) {
		spdlog::error("pixelEditor smoke: File Open image failed");
		return false;
	}
	{
		rigkit::ecs::CPixelWorkingRaster file;
		if (!rigkit::pixel::loadRgbaFile(png, file) || file.empty()) {
			spdlog::error("pixelEditor smoke: File Open could not reread '{}'", png);
			return false;
		}
		auto& live = m_plotter->doc();
		if (live.canvas().title != "smoke" || live.canvas().width != file.w ||
			live.canvas().height != file.h || !live.render()) {
			spdlog::error("pixelEditor smoke: File Open image bad title='{}' {}x{} (file {}x{})",
						  live.canvas().title, live.canvas().width, live.canvas().height, file.w,
						  file.h);
			return false;
		}
		bool imageOn = false;
		bool ditherPresent = false;
		bool pixelatePresent = false;
		bool ditherOn = false;
		bool pixelateOn = false;
		for (const auto& step : live.chain().steps) {
			if (step.effectId == rigkit::ecs::kPixelFxImage && step.enabled) {
				imageOn = true;
			} else if (step.effectId == rigkit::ecs::kPixelFxDither) {
				ditherPresent = true;
				ditherOn = step.enabled;
			} else if (step.effectId == rigkit::ecs::kPixelFxPixelate) {
				pixelatePresent = true;
				pixelateOn = step.enabled;
			}
		}
		if (!imageOn || !ditherPresent || !pixelatePresent || ditherOn || pixelateOn) {
			spdlog::error(
				"pixelEditor smoke: File Open chain image={} dither={}({}) pixelate={}({})",
				imageOn, ditherPresent, ditherOn, pixelatePresent, pixelateOn);
			return false;
		}
		const uint8_t* rgba = nullptr;
		int pw = 0;
		int ph = 0;
		if (!live.getPresentRgba(rgba, pw, ph) || !rgba || pw != file.w || ph != file.h) {
			spdlog::error("pixelEditor smoke: File Open present {}x{} (file {}x{})", pw, ph, file.w,
						  file.h);
			return false;
		}
		int mismatch = 0;
		int samples = 0;
		const int n = file.w * file.h;
		const int stride = std::max(1, n / 4000);
		for (int i = 0; i < n; i += stride) {
			++samples;
			const uint8_t* shown = rgba + static_cast<size_t>(i) * 4;
			const uint8_t* src = file.rgba.data() + static_cast<size_t>(i) * 4;
			if (shown[0] != src[0] || shown[1] != src[1] || shown[2] != src[2]) {
				++mismatch;
			}
		}
		if (samples < 1 || mismatch > 0) {
			spdlog::error("pixelEditor smoke: File Open picture mismatch {}/{} samples", mismatch,
						  samples);
			return false;
		}
		spdlog::info("pixelEditor smoke: File Open image matches {}x{}", file.w, file.h);
	}
	constexpr int kNewSession = 0;
	constexpr int kImageSession = 1;
	spdlog::info("pixelEditor smoke: switch back to New session...");
	if (!ui->switchDocument(kNewSession)) {
		spdlog::error("pixelEditor smoke: switchDocument({}) failed", kNewSession);
		return false;
	}
	{
		auto& live = m_plotter->doc();
		if (live.canvas().title != "Untitled" || live.canvas().width != 640 ||
			live.canvas().height != 480) {
			spdlog::error("pixelEditor smoke: parked New session lost (title='{}' {}x{})",
						  live.canvas().title, live.canvas().width, live.canvas().height);
			return false;
		}
	}
	if (!ui->switchDocument(kImageSession) || m_plotter->doc().canvas().title != "smoke") {
		spdlog::error("pixelEditor smoke: switchDocument({}) failed title='{}'", kImageSession,
					  m_plotter->doc().canvas().title);
		return false;
	}
	spdlog::info("pixelEditor smoke: parallel New/Open/switch ok ({}x{})",
				 m_plotter->doc().canvas().width, m_plotter->doc().canvas().height);

	{
		auto& live = m_plotter->doc();
		const auto curves = live.addCurvesAdjustmentLayer("Curves");
		if (curves == entt::null ||
			!live.ecs().hasComponent<rigkit::ecs::CPixelAdjustment>(curves)) {
			spdlog::error("pixelEditor smoke: Curves adjustment layer failed");
			return false;
		}
		{
			// Identity Curves must not crush the present (GPU FBO A=0 fallback bug).
			live.bumpLayerContent(curves);
			if (!live.render()) {
				spdlog::error("pixelEditor smoke: identity Curves composite failed");
				return false;
			}
			const uint8_t* rgba = nullptr;
			int pw = 0, ph = 0;
			if (!live.getPresentRgba(rgba, pw, ph) || !rgba || pw < 1 || ph < 1) {
				spdlog::error("pixelEditor smoke: identity Curves present missing");
				return false;
			}
			uint32_t sum = 0;
			const int n = pw * ph;
			const int step = std::max(1, n / 2000);
			int samples = 0;
			for (int i = 0; i < n; i += step) {
				const uint8_t* p = rgba + static_cast<size_t>(i) * 4;
				sum += static_cast<uint32_t>(p[0]) + p[1] + p[2];
				++samples;
			}
			if (samples < 1 || (sum / static_cast<uint32_t>(samples * 3)) < 8) {
				spdlog::error("pixelEditor smoke: identity Curves crushed present to black");
				return false;
			}
		}
		auto& adj = live.ecs().getComponent<rigkit::ecs::CPixelAdjustment>(curves);
		adj.master.points = {{0.f, 0.f}, {0.5f, 0.35f}, {1.f, 1.f}};
		adj.master.preset = rigkit::ecs::CCurve::Preset::Custom;
		rigkit::curve::ensureValid(adj.master);
		live.bumpLayerContent(curves);
		if (!live.render()) {
			spdlog::error("pixelEditor smoke: Curves composite failed");
			return false;
		}
		spdlog::info("pixelEditor smoke: Curves adjustment ok");

		const auto levels = live.addLevelsAdjustmentLayer("Levels");
		if (levels == entt::null ||
			!live.ecs().hasComponent<rigkit::ecs::CPixelAdjustment>(levels)) {
			spdlog::error("pixelEditor smoke: Levels adjustment layer failed");
			return false;
		}
		auto& lev = live.ecs().getComponent<rigkit::ecs::CPixelAdjustment>(levels);
		lev.inBlack = 0.08f;
		lev.inWhite = 0.92f;
		lev.inGamma = 1.1f;
		live.bumpLayerContent(levels);
		if (!live.render()) {
			spdlog::error("pixelEditor smoke: Levels composite failed");
			return false;
		}
		spdlog::info("pixelEditor smoke: Levels adjustment ok");

		const auto bc = live.addBrightnessContrastAdjustmentLayer("Brightness/Contrast");
		if (bc == entt::null || !live.ecs().hasComponent<rigkit::ecs::CPixelAdjustment>(bc)) {
			spdlog::error("pixelEditor smoke: Brightness/Contrast adjustment layer failed");
			return false;
		}
		auto& bcAdj = live.ecs().getComponent<rigkit::ecs::CPixelAdjustment>(bc);
		bcAdj.brightness = 0.1f;
		bcAdj.contrast = 1.15f;
		bcAdj.saturation = 1.05f;
		live.bumpLayerContent(bc);
		if (!live.render()) {
			spdlog::error("pixelEditor smoke: Brightness/Contrast composite failed");
			return false;
		}
		spdlog::info("pixelEditor smoke: Brightness/Contrast adjustment ok");

		const auto hs = live.addHueSaturationAdjustmentLayer("Hue/Saturation");
		if (hs == entt::null || !live.ecs().hasComponent<rigkit::ecs::CPixelAdjustment>(hs)) {
			spdlog::error("pixelEditor smoke: Hue/Saturation adjustment layer failed");
			return false;
		}
		auto& hsAdj = live.ecs().getComponent<rigkit::ecs::CPixelAdjustment>(hs);
		hsAdj.hue = 12.f;
		hsAdj.hslSaturation = 1.1f;
		hsAdj.lightness = 0.02f;
		live.bumpLayerContent(hs);
		if (!live.render()) {
			spdlog::error("pixelEditor smoke: Hue/Saturation composite failed");
			return false;
		}
		spdlog::info("pixelEditor smoke: Hue/Saturation adjustment ok");

		{
			const auto solidFx = live.addSolidLayer("Style solid");
			if (solidFx == entt::null) {
				spdlog::error("pixelEditor smoke: solid for styles failed");
				return false;
			}
			auto& Ls = live.ecs().getComponent<rigkit::ecs::CPixelLayer>(solidFx);
			Ls.solidR = 0.9f;
			Ls.solidG = 0.3f;
			Ls.solidB = 0.2f;
			Ls.solidA = 1.f;
			rigkit::ecs::CPixelLayerEffects fx;
			fx.colorOverlay = true;
			fx.overlayR = 0.2f;
			fx.overlayG = 0.6f;
			fx.overlayB = 1.f;
			fx.overlayOpacity = 0.35f;
			fx.stroke = true;
			fx.strokeSize = 2;
			fx.dropShadow = true;
			fx.shadowBlur = 4;
			fx.shadowOffsetX = 3;
			fx.shadowOffsetY = 3;
			live.ecs().registry().emplace_or_replace<rigkit::ecs::CPixelLayerEffects>(solidFx, fx);
			live.bumpLayerContent(solidFx);
			if (!live.render()) {
				spdlog::error("pixelEditor smoke: layer styles composite failed");
				return false;
			}
			spdlog::info("pixelEditor smoke: layer styles (overlay/stroke/shadow) ok");
		}
	}

	// Optional pro-print path when myProfiles is deployed next to the exe.
	{
		const std::string profiles = AppPaths::joinPath(AppPaths::getDataDir(), "icc/myProfiles");
		rigkit::color::setProfilesRoot(profiles);
		const std::string srgb = rigkit::color::resolveWellKnownProfile("srgb");
		const std::string pso = rigkit::color::resolveWellKnownProfile("pso-coated-v3");
		if (srgb.empty() || pso.empty()) {
			spdlog::info("pixelEditor smoke: skip CMYK ICC path (profiles root empty)");
		} else {
			// Parked New session still has a Paint overlay; image session may not.
			if (!ui->switchDocument(kNewSession)) {
				spdlog::error("pixelEditor smoke: switch to New for CMYK failed");
				return false;
			}
			auto& live = m_plotter->doc();
			live.ensureProjectEnvelope({});
			if (auto* proj = live.projectEnvelope()) {
				proj->outputProfile = pso;
				proj->untaggedRgbProfile = "srgb";
				proj->pdfX = "PDF/X-4";
			}
			if (!live.convertColorMode(rigkit::ecs::PixelColorMode::CMYK) ||
				!live.canvas().isCmyk()) {
				spdlog::error("pixelEditor smoke: RGB to CMYK convert failed");
				return false;
			}
			entt::entity paint = entt::null;
			for (auto e : live.layerEntities()) {
				if (live.ecs().hasComponent<rigkit::ecs::CPixelLayer>(e) &&
					live.ecs().getComponent<rigkit::ecs::CPixelLayer>(e).name == "Paint") {
					paint = e;
				}
			}
			if (paint == entt::null) {
				paint = live.addOverlayLayer("Paint");
			}
			auto brush = live.brushes().current();
			if (paint == entt::null || !live.paintDab(paint, 40.f, 40.f, brush) || !live.render()) {
				spdlog::error("pixelEditor smoke: CMYK paint failed");
				return false;
			}
			const std::string tif = AppPaths::joinPath(exportDir, "smoke_cmyk.tif");
			if (!live.exportFile(tif) || !std::filesystem::exists(tif)) {
				spdlog::error("pixelEditor smoke: CMYK TIFF export failed");
				return false;
			}
			const std::string cmykPsdIcc = AppPaths::joinPath(exportDir, "smoke_cmyk_icc.psd");
			if (!live.exportFile(cmykPsdIcc) || !live.importFile(cmykPsdIcc) ||
				!live.canvas().isCmyk()) {
				spdlog::error("pixelEditor smoke: CMYK PSD (ICC path) failed");
				return false;
			}
			spdlog::info("pixelEditor smoke: CMYK mode + TIFF + PSD ok");

			const std::string pdfPath = AppPaths::joinPath(exportDir, "smoke_pdfx.pdf");
			if (!live.exportFile(pdfPath) || !std::filesystem::exists(pdfPath)) {
				spdlog::error("pixelEditor smoke: Export PDF/X failed");
				return false;
			}
			{
				std::ifstream in(pdfPath, std::ios::binary);
				std::string bytes((std::istreambuf_iterator<char>(in)),
								  std::istreambuf_iterator<char>());
				if (bytes.find("%PDF") == std::string::npos) {
					spdlog::error("pixelEditor smoke: PDF missing %PDF header");
					return false;
				}
				if (bytes.find("/OutputIntent") == std::string::npos &&
					bytes.find("OutputIntent") == std::string::npos &&
					bytes.find("GTS_PDFX") == std::string::npos) {
					spdlog::error("pixelEditor smoke: PDF missing OutputIntent / PDF/X mark");
					return false;
				}
			}
			spdlog::info("pixelEditor smoke: PDF/X ok");

			if (!live.convertColorMode(rigkit::ecs::PixelColorMode::RGB)) {
				spdlog::error("pixelEditor smoke: CMYK to RGB convert failed");
				return false;
			}
		}
	}
	return true;
}

bool PixelEditorApp::runBatch() {
	namespace fs = std::filesystem;
	if (!m_plotter || !m_document) {
		spdlog::error("batch: missing plotter or document pack");
		return false;
	}
	if (m_recipePath.empty() || m_batchIn.empty() || m_batchOut.empty()) {
		spdlog::error("batch: need --recipe <file.rig> --in <dir> --out <dir>");
		return false;
	}
	if (!fs::is_regular_file(m_recipePath)) {
		spdlog::error("batch: recipe not found '{}'", m_recipePath);
		return false;
	}
	if (!fs::is_directory(m_batchIn)) {
		spdlog::error("batch: input folder not found '{}'", m_batchIn);
		return false;
	}
	std::error_code ec;
	fs::create_directories(m_batchOut, ec);
	if (ec) {
		spdlog::error("batch: cannot create output '{}': {}", m_batchOut, ec.message());
		return false;
	}

	// One .rigz smart object per scan: recipe Curves/Levels + original packed
	// under data/links/. Disk originals are never overwritten. Relay places
	// these packages; PNG/PDF export happens later from the picture book.
	static const char* kExt[] = {".png", ".jpg", ".jpeg", ".bmp", ".tif", ".tiff", ".tga", ".gif"};
	auto isStill = [&](const fs::path& p) {
		std::string ext = p.extension().string();
		for (auto& c : ext) {
			c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
		for (const char* e : kExt) {
			if (ext == e) {
				return true;
			}
		}
		return false;
	};

	auto& doc = m_plotter->doc();
	auto& ecs = doc.ecs();
	int ok = 0;
	int fail = 0;
	for (const auto& entry : fs::directory_iterator(m_batchIn, ec)) {
		if (ec || !entry.is_regular_file(ec)) {
			continue;
		}
		const fs::path src = entry.path();
		if (!isStill(src)) {
			continue;
		}
		if (!doc.loadProject(*m_document, m_recipePath)) {
			spdlog::error("batch: failed to load recipe '{}'", m_recipePath);
			++fail;
			continue;
		}
		doc.canvas().sizeLocked = false;
		if (!doc.loadImage(src.string())) {
			spdlog::error("batch: load failed '{}'", src.string());
			++fail;
			continue;
		}
		doc.canvas().title = src.stem().string();
		doc.canvas().markAllDirty();
		if (!doc.render()) {
			spdlog::error("batch: render failed '{}'", src.string());
			++fail;
			continue;
		}

		const fs::path dest = fs::path(m_batchOut) / (src.stem().string() + ".rigz");
		const fs::path staging =
			fs::temp_directory_path() /
			("pixel-rigz-" +
			 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		fs::create_directories(staging, ec);
		if (ec) {
			spdlog::error("batch: cannot stage '{}'", staging.string());
			++fail;
			continue;
		}

		// Mirror Relay save: collect into the package, write .rig with package
		// paths, zip, then restore live absolute links (batch reloads next).
		std::vector<std::pair<entt::entity, std::string>> liveLinks;
		for (auto e : ecs.view<rigkit::ecs::CAssetRef>()) {
			liveLinks.emplace_back(e, ecs.getComponent<rigkit::ecs::CAssetRef>(e).path);
		}
		auto feedImageStep = [&]() -> rigkit::ecs::CPixelEffectStep* {
			for (auto& step : doc.chain().steps) {
				if (step.phase == rigkit::ecs::PixelEffectPhase::Generate &&
					step.effectId == rigkit::ecs::kPixelFxImage) {
					return &step;
				}
			}
			return nullptr;
		};
		std::string liveMedia;
		if (auto* feed = feedImageStep()) {
			liveMedia = rigkit::pixel::decodeImageGen(feed->optionsJson).mediaPath;
		}
		doc.ensureProjectEnvelope((staging / (src.stem().string() + ".rig")).string());
		doc.ensureSourceAsset();
		std::string collectErr;
		if (!rigkit::project::collectLinkedAssets(ecs, staging.string(), &collectErr)) {
			spdlog::error("batch: collect links failed '{}': {}", dest.string(), collectErr);
			fs::remove_all(staging, ec);
			++fail;
			continue;
		}
		auto pathFromAsset = [&](uint32_t id) -> std::string {
			if (id == 0) {
				return {};
			}
			const auto e = static_cast<entt::entity>(id);
			if (!ecs.registry().valid(e) || !ecs.hasComponent<rigkit::ecs::CAssetRef>(e)) {
				return {};
			}
			return ecs.getComponent<rigkit::ecs::CAssetRef>(e).path;
		};
		if (auto* feed = feedImageStep()) {
			auto s = rigkit::pixel::decodeImageGen(feed->optionsJson);
			const std::string packed = pathFromAsset(s.asset);
			if (!packed.empty()) {
				s.mediaPath = packed;
				feed->optionsJson = rigkit::pixel::encodeImageGen(s);
			}
		}
		for (auto e : doc.layerEntities()) {
			if (!ecs.hasComponent<rigkit::ecs::CPixelLayer>(e)) {
				continue;
			}
			auto& L = ecs.getComponent<rigkit::ecs::CPixelLayer>(e);
			const std::string img = pathFromAsset(L.image);
			if (!img.empty()) {
				L.imagePath = img;
			}
			const std::string mask = pathFromAsset(L.maskAsset);
			if (!mask.empty()) {
				L.maskPath = mask;
			}
		}

		auto restoreFeedMedia = [&]() {
			if (liveMedia.empty()) {
				return;
			}
			if (auto* feed = feedImageStep()) {
				auto s = rigkit::pixel::decodeImageGen(feed->optionsJson);
				s.mediaPath = liveMedia;
				feed->optionsJson = rigkit::pixel::encodeImageGen(s);
			}
		};

		const fs::path tempRig = staging / (src.stem().string() + ".rig");
		if (!m_document->serializer().save(ecs, tempRig.string())) {
			spdlog::error("batch: write staged .rig failed '{}'", tempRig.string());
			for (const auto& [e, path] : liveLinks) {
				if (ecs.registry().valid(e) && ecs.hasComponent<rigkit::ecs::CAssetRef>(e)) {
					ecs.getComponent<rigkit::ecs::CAssetRef>(e).path = path;
				}
			}
			restoreFeedMedia();
			fs::remove_all(staging, ec);
			++fail;
			continue;
		}
		std::string zipErr;
		if (!rigkit::project::writeRigz(dest.string(), tempRig.string(), staging.string(),
										&zipErr)) {
			spdlog::error("batch: write .rigz failed '{}': {}", dest.string(), zipErr);
			for (const auto& [e, path] : liveLinks) {
				if (ecs.registry().valid(e) && ecs.hasComponent<rigkit::ecs::CAssetRef>(e)) {
					ecs.getComponent<rigkit::ecs::CAssetRef>(e).path = path;
				}
			}
			restoreFeedMedia();
			fs::remove_all(staging, ec);
			++fail;
			continue;
		}
		for (const auto& [e, path] : liveLinks) {
			if (ecs.registry().valid(e) && ecs.hasComponent<rigkit::ecs::CAssetRef>(e)) {
				ecs.getComponent<rigkit::ecs::CAssetRef>(e).path = path;
			}
		}
		restoreFeedMedia();
		fs::remove_all(staging, ec);
		spdlog::info("batch: {} -> {} (sidecar packed)", src.filename().string(), dest.string());
		++ok;
	}
	if (ok == 0 && fail == 0) {
		spdlog::error("batch: no still images in '{}'", m_batchIn);
		return false;
	}
	spdlog::info("batch: wrote {} .rigz smart object(s), {} failed", ok, fail);
	return fail == 0;
}
