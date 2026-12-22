#include "rendering/MRendering.h"

#include "rendering/RendererRegistry.h"

#include <algorithm>
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

namespace rigkit {

MRendering::MRendering() {}

MRendering::~MRendering() {
	cleanup();
}

void MRendering::cleanup() {
	m_mainRenderer.reset();
}

void MRendering::setMainRenderer(std::shared_ptr<IRenderer> renderer) {
	m_mainRenderer = std::move(renderer);
}

std::shared_ptr<IRenderer> MRendering::getMainRenderer() const {
	return m_mainRenderer;
}

int MRendering::onRendererChanged(RendererChanged fn) {
	if (!fn) {
		return 0;
	}
	const int token = m_nextToken++;
	m_listeners.emplace_back(token, std::move(fn));
	return token;
}

void MRendering::removeRendererChanged(int token) {
	m_listeners.erase(std::remove_if(m_listeners.begin(), m_listeners.end(),
									 [token](const auto& l) { return l.first == token; }),
					  m_listeners.end());
}

bool MRendering::isMainRenderer(const RendererId& id) const {
	return m_mainRenderer &&
		   normalizeRendererId(m_mainRenderer->getId()) == normalizeRendererId(id);
}

bool MRendering::requestMainRenderer(const RendererId& id) {
	if (!RendererRegistry::instance().has(id)) {
		spdlog::warn("[MRendering] renderer \"{}\" is not registered; swap not queued", id);
		return false;
	}
	m_pending = normalizeRendererId(id);
	m_hasPending = true;
	return true;
}

bool MRendering::applyPendingRenderer(int designW, int designH, int fbW, int fbH) {
	if (!m_hasPending) {
		return false;
	}
	m_hasPending = false;
	if (isMainRenderer(m_pending)) {
		return false;
	}
	return switchMainRenderer(m_pending, designW, designH, fbW, fbH);
}

bool MRendering::switchMainRenderer(const RendererId& id, int designW, int designH, int fbW,
									int fbH) {
	if (isMainRenderer(id)) {
		return true;
	}
	auto next = createRenderer(id);
	if (!next) {
		spdlog::error("[MRendering] no factory for renderer \"{}\"", id);
		return false;
	}
	if (!next->initialize(designW, designH)) {
		spdlog::error("[MRendering] {} failed to initialize at {}x{}; keeping the current renderer",
					  next->getName(), designW, designH);
		next->shutdown();
		return false;
	}
	next->setFramebufferSize(fbW > 0 ? fbW : designW, fbH > 0 ? fbH : designH);

	std::shared_ptr<IRenderer> before = std::move(m_mainRenderer);
	if (before) {
		next->setTextBackend(before->textBackend());
	}
	m_mainRenderer = next;
	spdlog::info("[MRendering] main renderer {} -> {}", before ? before->getName() : "none",
				 next->getName());
	// Copy: a listener may add or remove listeners while it re-points.
	const auto listeners = m_listeners;
	for (const auto& l : listeners) {
		l.second(before.get(), next.get());
	}
	if (before) {
		before->setTextBackend(nullptr);
		before->shutdown();
	}
	return true;
}

rigkit::json MRendering::getSettings() const {
	// Main renderer type only - not ECS scene or Graphics wrappers.
	rigkit::json j;
	if (m_mainRenderer) {
		j["mainRenderer"] = m_mainRenderer->getId();
	}
	return j;
}

void MRendering::setSettings(const rigkit::json& settings) {
	(void)settings;
	// Main renderer is created by the engine from window / registry, not from
	// this blob. Association metadata for deleted entity maps is ignored.
}

std::shared_ptr<IRenderer> createRenderer(const RendererId& id) {
	return RendererRegistry::instance().create(id);
}

std::vector<RendererId> availableRendererIds() {
	return RendererRegistry::instance().ids();
}

} // namespace rigkit
