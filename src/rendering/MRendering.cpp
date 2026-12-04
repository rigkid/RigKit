#include "rendering/MRendering.h"

#include "rendering/RendererRegistry.h"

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
