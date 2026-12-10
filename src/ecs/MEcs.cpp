#include "ecs/MEcs.h"

#include <algorithm>
#include <utility>

#include <spdlog/spdlog.h>

#include "ecs/ComponentSerializerRegistry.h"

namespace rigkit {

void warnComponentHasNoProperties(const std::string& name) {
	spdlog::warn("[Property Inspector] component '{}' has no GetProperties() - no fields shown. "
				 "Add one, or declare kNoProperties to opt out.",
				 name);
}

MEcs::MEcs() {
	m_eventSystem = std::make_unique<rigkit::ecs::SEvent>();
	m_serializers = std::make_unique<project::ComponentSerializerRegistry>();
}

MEcs::~MEcs() {
	clear();
}

project::ComponentSerializerRegistry& MEcs::serializers() {
	return *m_serializers;
}

const project::ComponentSerializerRegistry& MEcs::serializers() const {
	return *m_serializers;
}

entt::entity MEcs::createEntity(const std::string& name) {
	auto entity = m_registry.create();
	m_entities.push_back(entity);

	if (!name.empty()) {
		m_namedEntities[name] = entity;
	}

	return entity;
}

void MEcs::trackEntity(entt::entity entity) {
	if (entity == entt::null || !m_registry.valid(entity)) {
		return;
	}
	if (std::find(m_entities.begin(), m_entities.end(), entity) != m_entities.end()) {
		return;
	}
	m_entities.push_back(entity);
}

void MEcs::destroyEntity(entt::entity entity) {
	for (auto it = m_namedEntities.begin(); it != m_namedEntities.end(); ++it) {
		if (it->second == entity) {
			m_namedEntities.erase(it);
			break;
		}
	}

	auto it = std::find(m_entities.begin(), m_entities.end(), entity);
	if (it != m_entities.end()) {
		m_entities.erase(it);
	}

	m_registry.destroy(entity);
}

entt::entity MEcs::findEntity(const std::string& name) {
	auto it = m_namedEntities.find(name);
	if (it != m_namedEntities.end()) {
		return it->second;
	}
	return entt::null;
}

std::string MEcs::entityName(entt::entity entity) const {
	for (const auto& [name, ent] : m_namedEntities) {
		if (ent == entity) {
			return name;
		}
	}
	return {};
}

void MEcs::setEntityName(entt::entity entity, const std::string& name) {
	for (auto it = m_namedEntities.begin(); it != m_namedEntities.end();) {
		if (it->second == entity) {
			it = m_namedEntities.erase(it);
		} else {
			++it;
		}
	}
	if (name.empty() || !m_registry.valid(entity)) {
		return;
	}
	std::string unique = name;
	int suffix = 2;
	while (true) {
		const auto it = m_namedEntities.find(unique);
		if (it == m_namedEntities.end() || it->second == entity) {
			break;
		}
		unique = name + " (" + std::to_string(suffix++) + ")";
	}
	m_namedEntities[unique] = entity;
}

bool MEcs::hasRegisteredComponent(const ComponentTypeInfo& info, entt::entity entity) const {
	return info.has && info.has(const_cast<entt::registry&>(m_registry), entity);
}

std::vector<sProp> MEcs::registeredProperties(const ComponentTypeInfo& info,
											  entt::entity entity) const {
	if (!info.properties) {
		return {};
	}
	return info.properties(const_cast<entt::registry&>(m_registry), entity);
}

void MEcs::storeSystem(const std::string& name, SystemPhase phase, SystemFn fn) {
	for (auto& entry : m_systems) {
		if (entry.name == name && entry.phase == phase) {
			entry.fn = std::move(fn);
			return;
		}
	}
	m_systems.push_back(SystemEntry{name, phase, std::move(fn)});
}

bool MEcs::hasSystem(const std::string& name) const {
	for (const auto& entry : m_systems) {
		if (entry.name == name) {
			return true;
		}
	}
	return false;
}

void MEcs::runSystems(SystemPhase phase, float dt) {
	for (auto& entry : m_systems) {
		if (entry.phase == phase && entry.fn) {
			entry.fn(dt);
		}
	}
}

void MEcs::updateSystems(float deltaTime) {
	// Host event bus always runs; packs register the rest via SystemRegistry.
	if (m_eventSystem) {
		m_eventSystem->update();
	}
	runSystems(SystemPhase::Update, deltaTime);
}

void MEcs::renderSystems() {
	if (m_inDrawPhase) {
		return;
	}
	m_inDrawPhase = true;
	runSystems(SystemPhase::Draw, 0.0f);
	m_inDrawPhase = false;
}

void MEcs::clear() {
	m_registry.clear();
	m_namedEntities.clear();
	m_entities.clear();
}

void MEcs::exchangeDocument(EcsDocument& parked) {
	// swap() rebinds pool owners. std::swap would move through a temporary and
	// leave those pointers on the wrong registry.
	m_registry.swap(parked.registry);
	std::swap(m_namedEntities, parked.names);
	std::swap(m_entities, parked.entities);
}

size_t MEcs::getEntityCount() const {
	return m_entities.size();
}

std::vector<entt::entity> MEcs::getAllEntities() const {
	return m_entities;
}

rigkit::json MEcs::getSettings() const {
	rigkit::json j;
	j["entities"] = rigkit::json::array();
	for (auto entity : m_entities) {
		rigkit::json entityJson;
		entityJson["id"] = static_cast<uint32_t>(entity);
		for (const auto& [name, ent] : m_namedEntities) {
			if (ent == entity) {
				entityJson["name"] = name;
				break;
			}
		}
		j["entities"].push_back(entityJson);
	}
	return j;
}

void MEcs::setSettings(const rigkit::json& settings) {
	clear();
	if (!settings.contains("entities"))
		return;
	for (const auto& entityJson : settings["entities"]) {
		std::string name = entityJson.value("name", "");
		createEntity(name);
	}
}

} // namespace rigkit
