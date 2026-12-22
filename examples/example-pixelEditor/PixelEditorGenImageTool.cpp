#include "app.h"

#include "core/json.h"
#include "core/util/AppPaths.h"
#include "packs/rigColibri/src/rigColibri.h"
#include "packs/rigGenImage/src/GenImageModels.h"
#include "packs/rigGenImage/src/GenImageRequest.h"
#include "packs/rigGenImage/src/GenImageService.h"
#include "packs/rigGenImage/src/rigGenImage.h"
#include "packs/rigLlm/src/LlmChat.h"
#include "packs/rigLlm/src/rigLlm.h"
#include "packs/rigPixel/src/rigPixel.h"
#include "PixelDoc.h"
#include "RasterIO.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <spdlog/spdlog.h>
#include <string>
#include <utility>
#include <vector>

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
			const std::string dir =
				rigkit::appPaths::joinPath(rigkit::appPaths::getUserDataDir(), "genimage");
			std::error_code ec;
			fs::create_directories(dir, ec);
			const std::string tmp = rigkit::appPaths::joinPath(dir, "_tool_src.png");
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
			const std::string dir =
				rigkit::appPaths::joinPath(rigkit::appPaths::getUserDataDir(), "genimage");
			std::error_code ec;
			fs::create_directories(dir, ec);
			const std::string tmp = rigkit::appPaths::joinPath(dir, "_tool_mask.png");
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
