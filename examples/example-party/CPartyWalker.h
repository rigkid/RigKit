#pragma once

#include <vector>

#include "ecs/PropertyReflection.h"

namespace party {

/**
 * @brief Third-person walk + look on a player entity.
 * @details `pad` picks the key set. Pad 0 is WASD and the arrow keys. Pad 1 is
 * IJKL. `cameraLead` is the walker the follow camera tracks.
 */
struct CPartyWalker {
	enum class Pad : int { Primary = 0, Secondary = 1 };

	Pad pad = Pad::Primary;
	bool cameraLead = true;
	float yaw = 0.f;
	float pitch = 0.22f;
	float speed = 3.4f;
	float sprint = 1.7f;
	float cameraDistance = 3.6f;
	float cameraHeight = 1.55f;
	float lookSensitivity = 0.0055f;

	std::vector<sProp> GetProperties() {
		static constexpr const char* kPadNames[] = {"Primary", "Secondary"};
		return {
			{0, "Pad", EPT_ENUM, reinterpret_cast<int*>(&pad), kPadNames, 2},
			{1, "Camera Lead", EPT_BOOL, &cameraLead},
			{2, "Yaw", EPT_FLOAT, &yaw},
			{3, "Pitch", EPT_FLOAT, &pitch},
			{4, "Speed", EPT_FLOAT, &speed},
			{5, "Sprint", EPT_FLOAT, &sprint},
			{6, "Camera Distance", EPT_FLOAT, &cameraDistance},
			{7, "Camera Height", EPT_FLOAT, &cameraHeight},
			{8, "Look Sensitivity", EPT_FLOAT, &lookSensitivity},
		};
	}
};

} // namespace party
