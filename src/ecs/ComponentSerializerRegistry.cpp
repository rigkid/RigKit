#include "ecs/ComponentSerializerRegistry.h"

#include <cstdint>
#include <spdlog/spdlog.h>
#include <unordered_set>

namespace rigkit {
namespace project {

void ComponentSerializerRegistry::registerSerializer(ComponentSerializer serializer) {
	for (const auto& existing : m_serializers) {
		if (existing.name == serializer.name) {
			return;
		}
	}
	// Refuse rather than invent one: a guessed id would write documents that
	// look valid and mean nothing to any other host.
	if (serializer.schemaId.empty()) {
		spdlog::error("[MEcs] codec '{}' has no schemaId - not registered", serializer.name);
		return;
	}
	for (const auto& existing : m_serializers) {
		if (existing.schemaId == serializer.schemaId) {
			spdlog::error("[MEcs] codec '{}' reuses schemaId '{}' from '{}' - not registered",
						  serializer.name, serializer.schemaId, existing.name);
			return;
		}
	}
	m_serializers.push_back(std::move(serializer));
}

bool ComponentSerializerRegistry::hasSchema(const std::string& schemaId) const {
	for (const auto& ser : m_serializers) {
		if (ser.schemaId == schemaId) {
			return true;
		}
	}
	return false;
}

std::vector<entt::entity> ComponentSerializerRegistry::collectEntities(entt::registry& reg) const {
	std::unordered_set<uint32_t> seen;
	std::vector<entt::entity> out;
	for (const auto& ser : m_serializers) {
		if (!ser.forEachEntity) {
			continue;
		}
		ser.forEachEntity(reg, [&](entt::entity e) {
			const uint32_t id = static_cast<uint32_t>(e);
			if (seen.insert(id).second) {
				out.push_back(e);
			}
		});
	}
	return out;
}

int ComponentSerializerRegistry::applyDeserializers(
	entt::registry& reg, entt::entity entity, const ordered_json& components,
	const std::vector<std::string>& skipSchemaIds) const {
	std::unordered_set<std::string> skip(skipSchemaIds.begin(), skipSchemaIds.end());
	int applied = 0;
	for (const auto& ser : m_serializers) {
		if (skip.count(ser.schemaId) || !components.contains(ser.schemaId) || !ser.deserialize) {
			continue;
		}
		// A component with no fields can be written as null; read it as empty.
		static const ordered_json kEmpty = ordered_json::object();
		const auto& blob = components[ser.schemaId];
		if (ser.deserialize(reg, entity, blob.is_null() ? kEmpty : blob)) {
			++applied;
		}
	}
	return applied;
}

int ComponentSerializerRegistry::applyContractRemaps(
	entt::registry& reg,
	const std::unordered_map<std::string, std::string>& nameByDocumentId) const {
	int applied = 0;
	for (const auto& ser : m_serializers) {
		if (!ser.remapContractReferences) {
			continue;
		}
		ser.remapContractReferences(reg, nameByDocumentId);
		++applied;
	}
	return applied;
}

int ComponentSerializerRegistry::applyContractEntityResolutions(
	entt::registry& reg,
	const std::unordered_map<std::string, entt::entity>& entityByDocumentId) const {
	int applied = 0;
	for (const auto& ser : m_serializers) {
		if (!ser.resolveEntityReferences) {
			continue;
		}
		ser.resolveEntityReferences(reg, entityByDocumentId);
		++applied;
	}
	return applied;
}

int ComponentSerializerRegistry::clearContractEntityStaging(entt::registry& reg) const {
	int applied = 0;
	for (const auto& ser : m_serializers) {
		if (!ser.clearPendingEntityReferences) {
			continue;
		}
		ser.clearPendingEntityReferences(reg);
		++applied;
	}
	return applied;
}

int ComponentSerializerRegistry::applySpatialFrameConversion(
	entt::registry& reg, const std::unordered_set<entt::entity>& members,
	const SpatialFrameConversion& conversion) const {
	int applied = 0;
	for (const auto& ser : m_serializers) {
		if (!ser.convertSpatialFrame) {
			continue;
		}
		ser.convertSpatialFrame(reg, members, conversion);
		++applied;
	}
	return applied;
}

} // namespace project
} // namespace rigkit
