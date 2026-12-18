#pragma once

#include <glm/glm.hpp>
#include <entt/entt.hpp>
#include <string>

#include "ecs/MEcs.h"

namespace balloon {

void registerComponents(rigkit::MEcs& ecs);
void buildScene(rigkit::MEcs& ecs);
entt::entity find(rigkit::MEcs& ecs, const char* name);
entt::entity worldEntity(rigkit::MEcs& ecs);
entt::entity cameraEntity(rigkit::MEcs& ecs);
int balloonCount(rigkit::MEcs& ecs);

/**
 * @brief Spawn a translucent balloon and Verlet rope at @p at.
 * @return Balloon entity, or `entt::null` when the scene has no world.
 */
entt::entity spawnBalloon(rigkit::MEcs& ecs, const glm::vec3& at);

/** @brief Verlet step: buoyancy, rope constraints, floor / balloon bounce. */
void stepBalloons(rigkit::MEcs& ecs, float dt);

bool viewportRay(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
				 glm::vec3& orig, glm::vec3& dir);
bool planeHit(const glm::vec3& orig, const glm::vec3& dir, float y, glm::vec3& out);

} // namespace balloon
