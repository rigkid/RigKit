#include "PackLoader.h"

#include "MPack.h"
#include "PackRegistry.h"

#include <spdlog/spdlog.h>

void rigkit::PackLoader::registerAvailablePacks(MPack* packManager,
												const std::vector<std::string>& packNames) {
	if (!packManager) {
		spdlog::error("[PackLoader] No pack manager provided");
		return;
	}

	std::vector<std::string> namesToRegister = packNames;
	if (namesToRegister.empty()) {
		namesToRegister = getAvailablePackNames();
	}

	for (const auto& name : namesToRegister) {
		if (registerPack(packManager, name)) {
			spdlog::info("[PackLoader] Successfully registered pack: {}", name);
		} else {
			spdlog::warn("[PackLoader] Failed to register pack: {}", name);
		}
	}
}

bool rigkit::PackLoader::registerPack(MPack* packManager, const std::string& packName) {
	if (!packManager) {
		spdlog::error("[PackLoader] No pack manager provided");
		return false;
	}

	auto pack = PackRegistry::instance().create(packName);
	if (pack) {
		packManager->registerPack(pack);
		return true;
	}
	spdlog::error("[PackLoader] Unknown pack: {} (not in PackRegistry for this link)", packName);
	return false;
}

std::vector<std::string> rigkit::PackLoader::getAvailablePackNames() {
	// Factories registered at static init for packs linked into this binary.
	return PackRegistry::instance().registeredNames();
}
