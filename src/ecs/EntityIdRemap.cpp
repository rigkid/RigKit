#include "ecs/EntityIdRemap.h"

#include <cstdlib>

namespace rigkit {
namespace project {

namespace {
constexpr char kEntityIdPrefix = 'e';
}

std::string entityIdString(entt::entity entity) {
	if (entity == entt::null) {
		return {};
	}
	return kEntityIdPrefix + std::to_string(static_cast<std::uint32_t>(entity));
}

entt::entity entityIdFromString(const std::string& id) {
	if (id.size() < 2 || id[0] != kEntityIdPrefix) {
		return entt::null;
	}
	char* end = nullptr;
	const unsigned long value = std::strtoul(id.c_str() + 1, &end, 10);
	if (end == nullptr || *end != '\0') {
		return entt::null;
	}
	return static_cast<entt::entity>(static_cast<std::uint32_t>(value));
}

} // namespace project
} // namespace rigkit
