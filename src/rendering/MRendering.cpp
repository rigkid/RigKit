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

bool MRendering::requestMainRenderer(RendererType type) {
	if (!RendererRegistry::instance().has(type)) {
		spdlog::warn("[MRendering] renderer type {} is not registered; swap not queued",
					 static_cast<int>(type));
		return false;
	}
	m_pending = type;
	m_hasPending = true;
	return true;
}

bool MRendering::applyPendingRenderer(int designW, int designH, int fbW, int fbH) {
	if (!m_hasPending) {
		return false;
	}
	m_hasPending = false;
	if (m_mainRenderer && m_mainRenderer->getType() == m_pending) {
		return false;
	}
	return switchMainRenderer(m_pending, designW, designH, fbW, fbH);
}

bool MRendering::switchMainRenderer(RendererType type, int designW, int designH, int fbW, int fbH) {
	if (m_mainRenderer && m_mainRenderer->getType() == type) {
		return true;
	}
	auto next = createRenderer(type);
	if (!next) {
		spdlog::error("[MRendering] no factory for renderer type {}", static_cast<int>(type));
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
		j["mainType"] = static_cast<int>(m_mainRenderer->getType());
	}
	return j;
}

void MRendering::setSettings(const rigkit::json& settings) {
	(void)settings;
	// Main renderer is created by the engine from window / registry, not from
	// this blob. Association metadata for deleted entity maps is ignored.
}

std::shared_ptr<IRenderer> createRenderer(RendererType type) {
	return RendererRegistry::instance().create(type);
}

RendererType getRendererTypeFromString(const std::string& name) {
	if (name == "opengl" || name == "OpenGL") {
		return RendererType::OpenGL;
	} else if (name == "blend2d" || name == "Blend2D") {
		return RendererType::Blend2D;
	}
	return RendererType::OpenGL;
}

std::vector<std::string> getAvailableRendererNames() {
	std::vector<std::string> names;
	for (RendererType type : RendererRegistry::instance().registeredTypes()) {
		switch (type) {
		case RendererType::OpenGL:
			names.emplace_back("OpenGL");
			break;
		case RendererType::Blend2D:
			names.emplace_back("Blend2D");
			break;
		}
	}
	return names;
}

} // namespace rigkit
