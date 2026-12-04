#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/ISettings.h"
#include "rendering/IRenderer.h"

/**
 * @brief Owns the engine main `IRenderer` (window present path).
 * @details Entity-keyed renderer / Graphics maps were removed - Canvas and
 * ECS systems use the main renderer or their own present path.
 */
namespace rigkit {
class MRendering : public ISettings {
  public:
	MRendering();
	~MRendering();
	void init() {}
	void shutdown() {}

	void setMainRenderer(std::shared_ptr<IRenderer> renderer);
	std::shared_ptr<IRenderer> getMainRenderer() const;

	void cleanup();

	json getSettings() const override;
	void setSettings(const json& settings) override;

  private:
	std::shared_ptr<IRenderer> m_mainRenderer;
};

RendererType getRendererTypeFromString(const std::string& name);
std::vector<std::string> getAvailableRendererNames();

} // namespace rigkit
