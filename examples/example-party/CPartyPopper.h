#pragma once

#include <entt/entt.hpp>
#include <vector>

#include "ecs/PropertyReflection.h"

namespace party {

/**
 * @brief Pull-string party popper.
 * @details `pull` is 0 at rest and 1 at full stretch. Crossing `pullThreshold`
 * pops once: confetti burst, wire hide, and the party wav.
 */
struct CPartyPopper {
	bool popped = false;
	float pull = 0.f;
	float pullThreshold = 0.62f;
	float restLength = 0.85f;
	entt::entity wire{entt::null};
	entt::entity emitter{entt::null};

	std::vector<sProp> GetProperties() {
		return {
			{0, "Popped", EPT_BOOL, &popped},
			{1, "Pull", EPT_FLOAT, &pull},
			{2, "Pull Threshold", EPT_FLOAT, &pullThreshold},
			{3, "Rest Length", EPT_FLOAT, &restLength},
		};
	}
};

} // namespace party
