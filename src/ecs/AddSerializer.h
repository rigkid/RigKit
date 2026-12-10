#pragma once

/**
 * @file
 * @brief Templates that register one component codec on `MEcs::serializers()`.
 * @details They stay inline so the host never needs to see the component type.
 */

#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "ecs/ComponentSerializerRegistry.h"
#include "ecs/MEcs.h"

namespace rigkit {
namespace project {

/**
 * @brief Register a typed component codec on a document registry.
 * @details Packs that own portable PODs call this from setup() with
 * `ecs->serializers()`. One schema id per call.
 */
template <typename T>
void addSerializer(
	ComponentSerializerRegistry& registry, const char* key, const char* schemaId,
	std::function<bool(entt::registry&, entt::entity, ordered_json&)> serializeFn,
	std::function<bool(entt::registry&, entt::entity, const ordered_json&)> deserializeFn,
	std::function<void(entt::registry&, const EntityIdMap&)> remapReferences = {},
	std::function<void(entt::registry&, const std::unordered_map<std::string, std::string>&)>
		remapContractReferences = {},
	std::function<void(entt::registry&, const std::unordered_map<std::string, entt::entity>&)>
		resolveEntityReferences = {},
	std::function<void(entt::registry&)> clearPendingEntityReferences = {},
	std::function<void(entt::registry&, const std::unordered_set<entt::entity>&,
					   const SpatialFrameConversion&)>
		convertSpatialFrame = {}) {
	ComponentSerializer ser;
	ser.name = key;
	ser.schemaId = schemaId;
	ser.hasComponent = [](entt::registry& reg, entt::entity e) { return reg.all_of<T>(e); };
	ser.forEachEntity = [](entt::registry& reg, std::function<void(entt::entity)> fn) {
		for (auto entity : reg.view<T>()) {
			fn(entity);
		}
	};
	ser.serialize = std::move(serializeFn);
	ser.deserialize = std::move(deserializeFn);
	ser.remapReferences = std::move(remapReferences);
	ser.remapContractReferences = std::move(remapContractReferences);
	ser.resolveEntityReferences = std::move(resolveEntityReferences);
	ser.clearPendingEntityReferences = std::move(clearPendingEntityReferences);
	ser.convertSpatialFrame = std::move(convertSpatialFrame);
	registry.registerSerializer(std::move(ser));
}

/**
 * @brief Announce a portable component and file its document codec.
 * @details The code pack that fulfills the POD calls this from setup(); the
 * data pack only registers the component. Named exceptions (Plot, Show,
 * Colorspace) file from their data home - see docs/packs_using.md. One schema
 * id per call. A second schema on the same POD stays `addSerializer`.
 */
template <typename T>
void registerComponent(
	MEcs& ecs, ComponentSerializerRegistry& registry, const char* name, const char* schemaId,
	std::function<bool(entt::registry&, entt::entity, ordered_json&)> serializeFn,
	std::function<bool(entt::registry&, entt::entity, const ordered_json&)> deserializeFn,
	std::function<void(entt::registry&, const EntityIdMap&)> remapReferences = {},
	std::function<void(entt::registry&, const std::unordered_map<std::string, std::string>&)>
		remapContractReferences = {},
	std::function<void(entt::registry&, const std::unordered_map<std::string, entt::entity>&)>
		resolveEntityReferences = {},
	std::function<void(entt::registry&)> clearPendingEntityReferences = {}) {
	ecs.registerComponent<T>(name, true);
	addSerializer<T>(registry, name, schemaId, std::move(serializeFn), std::move(deserializeFn),
					 std::move(remapReferences), std::move(remapContractReferences),
					 std::move(resolveEntityReferences), std::move(clearPendingEntityReferences));
}

/**
 * @brief Single bool field under a Contract / extension key (e.g. selectable.enabled).
 */
template <typename T, bool T::* Member>
void addBoolMemberSerializer(ComponentSerializerRegistry& registry, const char* key,
							 const char* schemaId, const char* fieldName) {
	const std::string field = fieldName;
	addSerializer<T>(
		registry, key, schemaId,
		[field](entt::registry& reg, entt::entity e, ordered_json& j) -> bool {
			if (!reg.all_of<T>(e)) {
				return false;
			}
			j[field] = reg.get<T>(e).*Member;
			return true;
		},
		[field](entt::registry& reg, entt::entity e, const ordered_json& j) -> bool {
			T c{};
			if (reg.all_of<T>(e)) {
				c = reg.get<T>(e);
			}
			c.*Member = j.value(field, c.*Member);
			reg.emplace_or_replace<T>(e, c);
			return true;
		});
}

/**
 * @brief Empty marker component - wire value is `{}`.
 */
template <typename T>
void addMarkerSerializer(ComponentSerializerRegistry& registry, const char* key,
						 const char* schemaId) {
	addSerializer<T>(
		registry, key, schemaId,
		[](entt::registry& reg, entt::entity e, ordered_json& j) -> bool {
			if (!reg.all_of<T>(e)) {
				return false;
			}
			(void)j;
			return true;
		},
		[](entt::registry& reg, entt::entity e, const ordered_json&) -> bool {
			reg.emplace_or_replace<T>(e, T{});
			return true;
		});
}

} // namespace project
} // namespace rigkit
