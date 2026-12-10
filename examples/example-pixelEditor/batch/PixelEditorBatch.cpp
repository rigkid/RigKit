#include "app.h"

#include "ecs/MEcs.h"
#include "packs/rigPixel/src/rigPixel.h"
#include "packs/rigProject/src/Rigz.h"
#include "packs/rigProject/src/rigProject.h"
#include "CAssetRef.h"
#include "CPixelLayer.h"
#include "PixelDoc.h"
#include "PixelEffectIds.h"
#include "PixelEffectOptions.h"

#include <cctype>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <string>
#include <utility>
#include <vector>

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
