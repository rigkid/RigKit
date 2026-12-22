#pragma once
#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "rendering/U_rendering.h"

namespace rigkit {

/**
 * @brief Id -> `IRenderer` factory table. A pack registers its renderer under its own id.
 * @details Ids are normalized (`normalizeRendererId`), so lookups ignore case. Not
 * thread-safe: register from pack `init`, create on the main thread.
 */
class RendererRegistry {
  public:
	using Factory = std::function<std::shared_ptr<IRenderer>()>;

	static RendererRegistry& instance() {
		static RendererRegistry registry;
		return registry;
	}

	/** @brief Register or replace the factory for @p id. Empty ids are ignored. */
	void registerFactory(const RendererId& id, Factory factory) {
		const RendererId key = normalizeRendererId(id);
		if (!key.empty() && factory) {
			factories[key] = std::move(factory);
		}
	}

	/** @brief Remove @p id (pack cleanup). A renderer already created keeps working. */
	void unregisterFactory(const RendererId& id) { factories.erase(normalizeRendererId(id)); }

	std::shared_ptr<IRenderer> create(const RendererId& id) const {
		auto it = factories.find(normalizeRendererId(id));
		return it != factories.end() ? it->second() : nullptr;
	}

	bool has(const RendererId& id) const {
		return factories.find(normalizeRendererId(id)) != factories.end();
	}

	/** @brief Registered ids, sorted. */
	std::vector<RendererId> ids() const {
		std::vector<RendererId> out;
		out.reserve(factories.size());
		for (const auto& kv : factories) {
			out.push_back(kv.first);
		}
		std::sort(out.begin(), out.end());
		return out;
	}

  private:
	std::unordered_map<RendererId, Factory> factories;
};

} // namespace rigkit
