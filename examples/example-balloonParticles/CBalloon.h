#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>
#include <vector>

#include "ecs/PropertyReflection.h"

namespace balloon {

/**
 * @brief Party balloon plus hanging rope.
 * @details Authored radius / buoyancy / drag / rope length sit on the POD.
 * `prev` and `ropePrev` are Verlet caches the step writes; they are not editor
 * fields. Rope points live on the rope `CMesh` (world space, identity transform).
 */
struct CBalloon {
	float radius = 0.28f;
	float buoyancy = 7.6f;
	float drag = 0.085f;
	float ropeLength = 1.18f;
	int ropeSegments = 10;
	entt::entity rope{entt::null};
	glm::vec3 prev{0.f};
	std::vector<glm::vec3> ropePrev;
	float age = 0.f;
	float phase = 0.f;
	int serial = 0;

	std::vector<sProp> GetProperties() {
		return {
			{0, "Radius", EPT_FLOAT, &radius},
			{1, "Buoyancy", EPT_FLOAT, &buoyancy},
			{2, "Drag", EPT_FLOAT, &drag},
			{3, "Rope Length", EPT_FLOAT, &ropeLength},
			{4, "Rope Segments", EPT_INT, &ropeSegments},
		};
	}
};

} // namespace balloon
