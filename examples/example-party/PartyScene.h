#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>
#include <string>
#include <vector>

#include "ecs/MEcs.h"
#include "CPartyWalker.h"

namespace party {

void registerComponents(rigkit::MEcs& ecs);
void buildScene(rigkit::MEcs& ecs);
entt::entity find(rigkit::MEcs& ecs, const char* name);
entt::entity cursorEntity(rigkit::MEcs& ecs);
entt::entity walkerEntity(rigkit::MEcs& ecs);
entt::entity cameraEntity(rigkit::MEcs& ecs);
glm::vec3 cursorPosition(rigkit::MEcs& ecs);
void setCursorPosition(rigkit::MEcs& ecs, const glm::vec3& position);
void syncCursorMesh(rigkit::MEcs& ecs);
void followCamera(rigkit::MEcs& ecs);
void applyWalkerPose(rigkit::MEcs& ecs);
entt::entity cameraLeadWalker(rigkit::MEcs& ecs);
std::vector<entt::entity> walkers(rigkit::MEcs& ecs);
CPartyWalker::Pad nextFreePad(rigkit::MEcs& ecs);
entt::entity spawnWalker(rigkit::MEcs& ecs, const glm::vec3& position, const std::string& name,
						 CPartyWalker::Pad pad);
void stretchPopperWire(rigkit::MEcs& ecs, entt::entity popper);
bool popPopper(rigkit::MEcs& ecs, entt::entity popper);
entt::entity popperFromHit(rigkit::MEcs& ecs, entt::entity hit);
bool viewportRay(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
				 glm::vec3& orig, glm::vec3& dir);
bool groundHit(const glm::vec3& orig, const glm::vec3& dir, glm::vec3& out);
entt::entity spawnPresent(rigkit::MEcs& ecs, const glm::vec3& position, float r, float g, float b,
						  const std::string& name);
entt::entity spawnPopper(rigkit::MEcs& ecs, const glm::vec3& position, const std::string& name);
entt::entity spawnLoaded(rigkit::MEcs& ecs, const std::string& path, const glm::vec3& position,
						 const std::string& name, std::string* error);
std::vector<entt::entity> spawnedModels(rigkit::MEcs& ecs);
std::string nextSpawnName(rigkit::MEcs& ecs, const char* prefix);

} // namespace party
