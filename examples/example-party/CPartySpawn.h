#pragma once

#include <string>
#include <vector>

#include "ecs/PropertyReflection.h"

namespace party {

/**
 * @brief Marks a model spawned from Windows > Models.
 */
struct CPartySpawn {
	std::string kind;
	std::string path;

	std::vector<sProp> GetProperties() {
		return {
			{0, "Kind", EPT_STRING, &kind},
			{1, "Path", EPT_STRING, &path},
		};
	}
};

} // namespace party
