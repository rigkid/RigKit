#pragma once

#include <functional>
#include <memory>
#include <string>
#include <utility>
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

	/** @brief Called after the main renderer was replaced; @p now is never null. */
	using RendererChanged = std::function<void(IRenderer* before, IRenderer* now)>;

	/**
	 * @brief Watch main-renderer swaps (hot reload).
	 * @details Holders of a raw `IRenderer*` (a `Graphics`, a pack overlay) re-point
	 * here instead of polling. Returns a token for `removeRendererChanged`.
	 */
	int onRendererChanged(RendererChanged fn);
	void removeRendererChanged(int token);

	/**
	 * @brief Ask for a different main renderer at the next frame boundary.
	 * @details Safe to call from UI, input or a pack mid-frame: the swap happens in
	 * `applyPendingRenderer`, which the engine runs before the frame is cleared, so a
	 * renderer is never torn down between its `beginFrame` and `endFrame`.
	 * @return false when @p id has no registered factory (nothing is queued).
	 */
	bool requestMainRenderer(const RendererId& id);

	/** @brief True when @p id (any case) is the current main renderer. */
	bool isMainRenderer(const RendererId& id) const;

	/** @brief True when a requested swap has not been applied yet. */
	bool hasPendingRenderer() const { return m_hasPending; }

	/**
	 * @brief Apply a queued `requestMainRenderer`, if any.
	 * @param designW Logical present size (ortho / artist coordinates).
	 * @param fbW Physical framebuffer size (HiDPI).
	 * @return true when the main renderer changed.
	 */
	bool applyPendingRenderer(int designW, int designH, int fbW, int fbH);

	/**
	 * @brief Replace the main renderer now, keeping the current one when the new one fails.
	 * @details Creates @p id from `RendererRegistry`, initializes it at the present
	 * size, carries the text backend over, publishes it, notifies `onRendererChanged`
	 * listeners, then shuts the old renderer down. Retained drawing state (matrix stack,
	 * gradient, font, open path) is not carried: it is per frame, and a frame never
	 * spans a swap. A no-op returning true when @p id is already the main renderer.
	 * @return false when the factory is missing or the new renderer fails to initialize.
	 */
	bool switchMainRenderer(const RendererId& id, int designW, int designH, int fbW, int fbH);

	void cleanup();

	json getSettings() const override;
	void setSettings(const json& settings) override;

  private:
	std::shared_ptr<IRenderer> m_mainRenderer;
	std::vector<std::pair<int, RendererChanged>> m_listeners;
	int m_nextToken = 1;
	bool m_hasPending = false;
	RendererId m_pending;
};

/** @brief Ids of every registered renderer, sorted (`"blend2d"`, `"opengl"`, ...). */
std::vector<RendererId> availableRendererIds();

} // namespace rigkit
