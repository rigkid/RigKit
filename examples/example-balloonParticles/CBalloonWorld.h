#pragma once

#include <vector>

#include "ecs/PropertyReflection.h"

namespace balloon {

/**
 * @brief Spawn cap and mouse plane for the balloon scene.
 * @details One entity. `spawnSerial` is the next balloon index (runtime).
 */
struct CBalloonWorld {
	int maxBalloons = 18;
	float mousePlaneY = 1.15f;
	float spawnLift = 0.42f;
	/// Balloons per second while the left mouse button is held.
	float spawnRate = 8.f;
	int spawnSerial = 0;

	std::vector<sProp> GetProperties() {
		return {
			{0, "Max Balloons", EPT_INT, &maxBalloons},
			{1, "Mouse Plane Y", EPT_FLOAT, &mousePlaneY},
			{2, "Spawn Lift", EPT_FLOAT, &spawnLift},
			{3, "Spawn Rate", EPT_FLOAT, &spawnRate},
		};
	}
};

} // namespace balloon
