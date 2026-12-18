#pragma once

#include <glm/glm.hpp>
#include <vector>

#include "ecs/PropertyReflection.h"

namespace party {

/**
 * @brief World point the Models window spawns onto.
 */
struct CPartyCursor {
	glm::vec3 position{0.f, 0.f, 0.f};
	float size = 0.18f;

	std::vector<sProp> GetProperties() {
		return {
			{0, "Position", EPT_VEC3, &position},
			{1, "Size", EPT_FLOAT, &size},
		};
	}
};

} // namespace party
