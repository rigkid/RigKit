#include "StageScene.h"

#include "CAssetRef.h"
#include "CCamera.h"
#include "CDrawStyle.h"
#include "CLight.h"
#include "CMesh.h"
#include "COrbitDrive.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CRigidbody.h"
#include "CSimCloth.h"
#include "CSimShape.h"
#include "CSphere.h"
#include "CStagePrefab.h"
#include "CStageScript.h"
#include "CTransform.h"
#include "OrbitNav.h"
#include "rig/create.h"
#include "simCreate.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cstdio>

namespace stage {

void registerComponents(rigkit::MEcs& ecs) {
	ecs.registerComponent<CStagePrefab>("StagePrefab", false);
	ecs.registerComponent<CStageScript>("StageScript", false);
}

entt::entity addImage(rigkit::MEcs& ecs, const std::string& name, const std::string& path) {
	auto entity = ecs.createEntity(name);
	rigkit::ecs::CAssetRef ref;
	ref.kind = rigkit::ecs::CAssetRef::Kind::Image;
	ref.path = path;
	ecs.addComponent(entity, ref);
	return entity;
}

void addFeatureActors(rigkit::MEcs& ecs) {
	rigkit::sim::makeWorld(ecs, {0.f, -9.81f, 0.f}, 4, "stage-world");
	auto ground =
		rigkit::sim::makePlane(ecs, {0.f, 1.f, 0.f}, 0.f, rigkit::sim::planeFill(), "stage-ground");
	rigkit::ecs::CRenderMaterial groundMat;
	groundMat.albedoR = 0.85f;
	groundMat.albedoG = 0.82f;
	groundMat.albedoB = 0.75f;
	groundMat.roughness = 0.92f;
	groundMat.metallic = 0.f;
	groundMat.albedoMap = addImage(ecs, "stage-checker", "meshes/checker.png");
	ecs.addComponent(ground, groundMat);
	auto& groundMesh = ecs.getComponent<rigkit::ecs::CMesh>(ground);
	groundMesh.texcoords = {{0.f, 0.f}, {6.f, 0.f}, {0.f, 6.f}, {6.f, 6.f}};
	rigkit::sim::makeWind(ecs, {1.f, 0.f, 0.2f}, 1.5f, "stage-wind");
	auto cloth = rigkit::sim::makeCloth(ecs, 8, 5, 0.18f, {-0.7f, 2.4f, -0.4f},
										rigkit::ecs::CSimCloth::Pin::TopCorners,
										rigkit::sim::clothFill(), "stage-cloth");
	rigkit::ecs::CRenderMaterial clothMat;
	const auto clothStyle = rigkit::sim::clothFill();
	clothMat.albedoR = clothStyle.fillR;
	clothMat.albedoG = clothStyle.fillG;
	clothMat.albedoB = clothStyle.fillB;
	clothMat.roughness = 0.85f;
	clothMat.metallic = 0.f;
	clothMat.doubleSided = true;
	ecs.addComponent(cloth, clothMat);

	rigkit::ecs::CDrawStyle ball;
	ball.setFillColor(0.95f, 0.45f, 0.18f);
	ball.hasStroke = false;
	auto ballEntity =
		rigkit::sim::makeSphere(ecs, {0.f, 2.6f, 0.6f}, 0.35f, 1.f, {0.4f, 0.f, 0.f}, ball, "ball");
	rigkit::ecs::CRenderMaterial ballMat;
	ballMat.albedoR = 0.95f;
	ballMat.albedoG = 0.45f;
	ballMat.albedoB = 0.18f;
	ballMat.metallic = 0.85f;
	ballMat.roughness = 0.28f;
	ecs.addComponent(ballEntity, ballMat);

	auto camera = rig::makeOrbitCamera(ecs, {0.f, 0.9f, 0.f}, 6.2f, 0.35f, true, "stage-camera");
	ecs.getComponent<rigkit::ecs::COrbitDrive>(camera).yaw = 0.65f;
	rig::orbitApply(ecs, camera);

	addPbrMaterialGrid(ecs);

	auto light =
		rig::makeLight(ecs, {0.f, 0.f, 0.f}, rigkit::ecs::CLight::Type::Directional, "stage-light");
	ecs.getComponent<rigkit::ecs::CTransform>(light).setEulerRadians({-0.9f, 0.35f, 0.f});
	auto& lightData = ecs.getComponent<rigkit::ecs::CLight>(light);
	lightData.banded = false;
	lightData.ambient = 0.22f;
	lightData.intensity = 1.15f;

	auto drop = ecs.createEntity("drop");
	CStagePrefab prefab;
	prefab.name = "drop";
	prefab.radius = 0.28f;
	prefab.mass = 0.8f;
	prefab.colorR = 0.25f;
	prefab.colorG = 0.55f;
	prefab.colorB = 0.95f;
	ecs.addComponent(drop, prefab);
	ecs.addComponent(drop, rigkit::ecs::CTransform{});

	auto sky = ecs.createEntity("stage-sky");
	rigkit::ecs::CRenderEnvironment environment;
	environment.hdri = addImage(ecs, "stage-sky-hdri", "env/sky.hdr");
	environment.intensity = 1.f;
	ecs.addComponent(sky, environment);

	auto play = ecs.createEntity("play");
	CStageScript script;
	script.path = "play.py";
	script.enabled = true;
	ecs.addComponent(play, script);
}

entt::entity create(rigkit::MEcs& ecs, const std::string& name) {
	auto entity = ecs.createEntity(name);
	ecs.addComponent(entity, rigkit::ecs::CTransform{});
	return entity;
}

void destroy(rigkit::MEcs& ecs, entt::entity entity) {
	if (!ecs.registry().valid(entity)) {
		return;
	}
	ecs.destroyEntity(entity);
}

entt::entity find(rigkit::MEcs& ecs, const std::string& name) {
	return ecs.findEntity(name);
}

bool simOwnsPose(rigkit::MEcs& ecs, entt::entity entity) {
	if (!ecs.registry().valid(entity)) {
		return false;
	}
	if (ecs.hasComponent<rigkit::ecs::CSimCloth>(entity)) {
		return true;
	}
	return ecs.hasComponent<rigkit::ecs::CRigidbody>(entity) &&
		   ecs.hasComponent<rigkit::ecs::CSimShape>(entity);
}

bool positionOf(rigkit::MEcs& ecs, entt::entity entity, glm::vec3& out) {
	if (!ecs.registry().valid(entity) || !ecs.hasComponent<rigkit::ecs::CTransform>(entity)) {
		return false;
	}
	out = ecs.getComponent<rigkit::ecs::CTransform>(entity).position;
	return true;
}

bool setPosition(rigkit::MEcs& ecs, entt::entity entity, glm::vec3 position) {
	if (simOwnsPose(ecs, entity)) {
		return false;
	}
	if (!ecs.registry().valid(entity) || !ecs.hasComponent<rigkit::ecs::CTransform>(entity)) {
		return false;
	}
	ecs.getComponent<rigkit::ecs::CTransform>(entity).position = position;
	return true;
}

bool velocityOf(rigkit::MEcs& ecs, entt::entity entity, glm::vec3& out) {
	if (!ecs.registry().valid(entity) || !ecs.hasComponent<rigkit::ecs::CRigidbody>(entity)) {
		return false;
	}
	out = ecs.getComponent<rigkit::ecs::CRigidbody>(entity).velocity;
	return true;
}

entt::entity spawn(rigkit::MEcs& ecs, const std::string& prefab, glm::vec3 at, glm::vec3 velocity) {
	entt::entity recipe = entt::null;
	for (auto entity : ecs.view<CStagePrefab>()) {
		if (ecs.getComponent<CStagePrefab>(entity).name == prefab) {
			recipe = entity;
			break;
		}
	}
	if (recipe == entt::null) {
		return entt::null;
	}

	const CStagePrefab& spec = ecs.getComponent<CStagePrefab>(recipe);
	rigkit::ecs::CDrawStyle style;
	style.setFillColor(spec.colorR, spec.colorG, spec.colorB);
	style.hasStroke = false;

	int n = 1;
	std::string name;
	do {
		name = spec.name + "-" + std::to_string(n++);
	} while (ecs.findEntity(name) != entt::null);

	auto spawned = rigkit::sim::makeSphere(ecs, at, spec.radius, spec.mass, velocity, style, name);
	rigkit::ecs::CRenderMaterial material;
	material.albedoR = spec.colorR;
	material.albedoG = spec.colorG;
	material.albedoB = spec.colorB;
	material.metallic = 0.05f;
	material.roughness = 0.4f;
	ecs.addComponent(spawned, material);
	return spawned;
}

int rigidbodyCount(rigkit::MEcs& ecs) {
	int count = 0;
	for (auto entity : ecs.view<rigkit::ecs::CRigidbody>()) {
		(void)entity;
		++count;
	}
	return count;
}

void addPbrMaterialGrid(rigkit::MEcs& ecs) {
	constexpr int kSteps = 5;
	constexpr float kRadius = 0.18f;
	constexpr float kSpacing = 0.48f;
	const float originX = 3.2f;
	const float originY = kRadius;
	const float originZ = -1.6f;
	rigkit::ecs::CDrawStyle style;
	style.setFillColor(1.f, 1.f, 1.f);
	style.hasStroke = false;

	for (int mi = 0; mi < kSteps; ++mi) {
		for (int ri = 0; ri < kSteps; ++ri) {
			const float metallic = static_cast<float>(mi) / static_cast<float>(kSteps - 1);
			const float roughness = static_cast<float>(ri) / static_cast<float>(kSteps - 1);
			char name[48];
			std::snprintf(name, sizeof(name), "pbr-m%i-r%i", mi, ri);
			const glm::vec3 at{originX + static_cast<float>(mi) * kSpacing, originY,
							   originZ + static_cast<float>(ri) * kSpacing};
			auto sphere = rig::makeSphere(ecs, kRadius, 2, style, name);
			ecs.getComponent<rigkit::ecs::CTransform>(sphere).position = at;
			rigkit::ecs::CRenderMaterial mat;
			mat.albedoR = 0.92f;
			mat.albedoG = 0.92f;
			mat.albedoB = 0.94f;
			mat.metallic = metallic;
			mat.roughness = std::max(roughness, 0.04f);
			ecs.addComponent(sphere, mat);
		}
	}
}

void prepareOpenedDocument(rigkit::MEcs& ecs) {
	bool anyActiveCamera = false;
	entt::entity firstCamera = entt::null;
	entt::entity activeCamera = entt::null;
	for (auto entity : ecs.view<rigkit::ecs::CCamera>()) {
		if (firstCamera == entt::null) {
			firstCamera = entity;
		}
		if (ecs.getComponent<rigkit::ecs::CCamera>(entity).active) {
			anyActiveCamera = true;
			activeCamera = entity;
			break;
		}
	}
	if (!anyActiveCamera && firstCamera != entt::null) {
		ecs.getComponent<rigkit::ecs::CCamera>(firstCamera).active = true;
		activeCamera = firstCamera;
	}
	if (activeCamera != entt::null && !ecs.hasComponent<rigkit::ecs::COrbitDrive>(activeCamera) &&
		ecs.hasComponent<rigkit::ecs::CTransform>(activeCamera)) {
		auto& xf = ecs.getComponent<rigkit::ecs::CTransform>(activeCamera);
		rigkit::ecs::COrbitDrive orbit;
		orbit.enabled = false;
		const glm::mat4 view = glm::inverse(xf.localMatrix());
		rig::orbitFromView(orbit, view, xf);
		ecs.addComponent(activeCamera, orbit);
		rig::orbitApply(ecs, activeCamera);
	}

	entt::entity keep = entt::null;
	for (auto entity : ecs.view<rigkit::ecs::CLight>()) {
		auto& light = ecs.getComponent<rigkit::ecs::CLight>(entity);
		if (!light.enabled) {
			continue;
		}
		if (light.type == rigkit::ecs::CLight::Type::Directional) {
			keep = entity;
			break;
		}
		if (keep == entt::null) {
			keep = entity;
		}
	}
	if (keep == entt::null) {
		return;
	}
	for (auto entity : ecs.view<rigkit::ecs::CLight>()) {
		ecs.getComponent<rigkit::ecs::CLight>(entity).enabled = (entity == keep);
	}
}

} // namespace stage
