#include "PartyScene.h"

#include "AssimpIO.h"
#include "CCamera.h"
#include "CDrawStyle.h"
#include "CLight.h"
#include "CMesh.h"
#include "CParticleEmitter.h"
#include "CRelationship.h"
#include "CRenderVisibility.h"
#include "CTransform.h"
#include "ObjIO.h"
#include "SHierarchy.h"
#include "SParticlesUpdate.h"
#include "rig/create.h"
#include "simCreate.h"

#include "CPartyCursor.h"
#include "CPartyPopper.h"
#include "CPartySpawn.h"
#include "CPartyWalker.h"

#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace party {
namespace {

entt::entity makeLineMesh(rigkit::MEcs& ecs, const std::string& name,
						  const std::vector<glm::vec3>& positions, rigkit::ecs::CMesh::Mode mode,
						  const rigkit::ecs::CDrawStyle& style) {
	auto entity = ecs.createEntity(name);
	rigkit::ecs::CTransform xf;
	ecs.addComponent(entity, xf);
	rigkit::ecs::CMesh mesh;
	mesh.mode = mode;
	mesh.positions = positions;
	ecs.addComponent(entity, mesh);
	ecs.addComponent(entity, style);
	return entity;
}

void parent(rigkit::MEcs& ecs, entt::entity child, entt::entity parentEntity) {
	rigkit::ecs::CRelationship rel;
	rel.parent = parentEntity;
	if (ecs.hasComponent<rigkit::ecs::CRelationship>(child)) {
		ecs.getComponent<rigkit::ecs::CRelationship>(child) = rel;
	} else {
		ecs.addComponent(child, rel);
	}
}

void place(rigkit::MEcs& ecs, entt::entity entity, const glm::vec3& position,
		   const glm::vec3& scale = {1.f, 1.f, 1.f}) {
	auto& xf = ecs.getComponent<rigkit::ecs::CTransform>(entity);
	xf.position = position;
	xf.scale = scale;
}

entt::entity makeBox(rigkit::MEcs& ecs, const std::string& name, const glm::vec3& position,
					 const glm::vec3& scale, const rigkit::ecs::CDrawStyle& style) {
	auto entity = rig::makeMeshBox(ecs, 1.f, style, name);
	place(ecs, entity, position, scale);
	return entity;
}

void attachSpawn(rigkit::MEcs& ecs, entt::entity entity, const std::string& kind,
				 const std::string& path) {
	CPartySpawn spawn;
	spawn.kind = kind;
	spawn.path = path;
	if (ecs.hasComponent<CPartySpawn>(entity)) {
		ecs.getComponent<CPartySpawn>(entity) = spawn;
	} else {
		ecs.addComponent(entity, spawn);
	}
}

} // namespace

void registerComponents(rigkit::MEcs& ecs) {
	ecs.registerComponent<CPartyCursor>("PartyCursor", true);
	ecs.registerComponent<CPartyWalker>("PartyWalker", true);
	ecs.registerComponent<CPartyPopper>("PartyPopper", true);
	ecs.registerComponent<CPartySpawn>("PartySpawn", true);
}

entt::entity find(rigkit::MEcs& ecs, const char* name) {
	return ecs.findEntity(name);
}

entt::entity cursorEntity(rigkit::MEcs& ecs) {
	return find(ecs, "party-cursor");
}

entt::entity walkerEntity(rigkit::MEcs& ecs) {
	return find(ecs, "walker");
}

entt::entity cameraEntity(rigkit::MEcs& ecs) {
	return find(ecs, "party-camera");
}

glm::vec3 cursorPosition(rigkit::MEcs& ecs) {
	const auto entity = cursorEntity(ecs);
	if (entity != entt::null && ecs.hasComponent<CPartyCursor>(entity)) {
		return ecs.getComponent<CPartyCursor>(entity).position;
	}
	return {};
}

void setCursorPosition(rigkit::MEcs& ecs, const glm::vec3& position) {
	const auto entity = cursorEntity(ecs);
	if (entity == entt::null || !ecs.hasComponent<CPartyCursor>(entity)) {
		return;
	}
	ecs.getComponent<CPartyCursor>(entity).position = position;
	syncCursorMesh(ecs);
}

void syncCursorMesh(rigkit::MEcs& ecs) {
	const auto entity = cursorEntity(ecs);
	if (entity == entt::null || !ecs.hasComponent<CPartyCursor>(entity) ||
		!ecs.hasComponent<rigkit::ecs::CTransform>(entity)) {
		return;
	}
	const auto& cursor = ecs.getComponent<CPartyCursor>(entity);
	ecs.getComponent<rigkit::ecs::CTransform>(entity).position = cursor.position;
	const float s = cursor.size > 0.02f ? cursor.size : 0.02f;
	if (ecs.hasComponent<rigkit::ecs::CMesh>(entity)) {
		auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(entity);
		mesh.positions = {{-s, 0.f, 0.f}, {s, 0.f, 0.f},  {0.f, -s, 0.f},
						  {0.f, s, 0.f},  {0.f, 0.f, -s}, {0.f, 0.f, s}};
		++mesh.revision;
	}
}

std::vector<entt::entity> walkers(rigkit::MEcs& ecs) {
	std::vector<entt::entity> out;
	for (auto entity : ecs.view<CPartyWalker>()) {
		out.push_back(entity);
	}
	return out;
}

entt::entity cameraLeadWalker(rigkit::MEcs& ecs) {
	entt::entity fallback = entt::null;
	for (auto entity : ecs.view<CPartyWalker>()) {
		if (fallback == entt::null) {
			fallback = entity;
		}
		if (ecs.getComponent<CPartyWalker>(entity).cameraLead) {
			return entity;
		}
	}
	return fallback;
}

CPartyWalker::Pad nextFreePad(rigkit::MEcs& ecs) {
	bool primary = false;
	bool secondary = false;
	for (auto entity : ecs.view<CPartyWalker>()) {
		const auto pad = ecs.getComponent<CPartyWalker>(entity).pad;
		if (pad == CPartyWalker::Pad::Primary) {
			primary = true;
		} else if (pad == CPartyWalker::Pad::Secondary) {
			secondary = true;
		}
	}
	if (!primary) {
		return CPartyWalker::Pad::Primary;
	}
	if (!secondary) {
		return CPartyWalker::Pad::Secondary;
	}
	return CPartyWalker::Pad::Secondary;
}

void applyWalkerPose(rigkit::MEcs& ecs) {
	for (auto walker : ecs.view<CPartyWalker, rigkit::ecs::CTransform>()) {
		const auto& walk = ecs.getComponent<CPartyWalker>(walker);
		ecs.getComponent<rigkit::ecs::CTransform>(walker).setEulerRadians({0.f, walk.yaw, 0.f});
	}
}

void followCamera(rigkit::MEcs& ecs) {
	const auto walker = cameraLeadWalker(ecs);
	const auto camera = cameraEntity(ecs);
	if (walker == entt::null || camera == entt::null || !ecs.hasComponent<CPartyWalker>(walker) ||
		!ecs.hasComponent<rigkit::ecs::CTransform>(walker) ||
		!ecs.hasComponent<rigkit::ecs::CTransform>(camera)) {
		return;
	}
	const auto& walk = ecs.getComponent<CPartyWalker>(walker);
	const auto& body = ecs.getComponent<rigkit::ecs::CTransform>(walker);
	const float cy = std::cos(walk.yaw);
	const float sy = std::sin(walk.yaw);
	const float cp = std::cos(walk.pitch);
	const float sp = std::sin(walk.pitch);
	const glm::vec3 lookAt = body.position + glm::vec3{0.f, 1.15f, 0.f};
	const glm::vec3 back{-sy * cp, sp, -cy * cp};
	const glm::vec3 eye =
		lookAt - back * walk.cameraDistance + glm::vec3{0.f, walk.cameraHeight - 1.15f, 0.f};
	rig::lookAt(ecs.getComponent<rigkit::ecs::CTransform>(camera), eye, lookAt);
}

void stretchPopperWire(rigkit::MEcs& ecs, entt::entity popper) {
	if (popper == entt::null || !ecs.hasComponent<CPartyPopper>(popper)) {
		return;
	}
	auto& pop = ecs.getComponent<CPartyPopper>(popper);
	if (pop.wire == entt::null || !ecs.hasComponent<rigkit::ecs::CMesh>(pop.wire)) {
		return;
	}
	auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(pop.wire);
	const float length = pop.restLength * (1.f + pop.pull * 0.85f);
	mesh.positions = {{0.f, 0.f, 0.f}, {0.f, -length, 0.f}};
	++mesh.revision;
	if (ecs.hasComponent<rigkit::ecs::CRenderVisibility>(pop.wire)) {
		ecs.getComponent<rigkit::ecs::CRenderVisibility>(pop.wire).visible = !pop.popped;
	}
}

bool popPopper(rigkit::MEcs& ecs, entt::entity popper) {
	if (popper == entt::null || !ecs.hasComponent<CPartyPopper>(popper)) {
		return false;
	}
	auto& pop = ecs.getComponent<CPartyPopper>(popper);
	if (pop.popped) {
		return false;
	}
	pop.popped = true;
	pop.pull = 1.f;
	stretchPopperWire(ecs, popper);
	if (pop.emitter != entt::null) {
		rigkit::ecs::triggerParticleBurst(ecs, pop.emitter, 220);
	}
	return true;
}

entt::entity popperFromHit(rigkit::MEcs& ecs, entt::entity hit) {
	if (hit == entt::null) {
		return entt::null;
	}
	if (ecs.hasComponent<CPartyPopper>(hit)) {
		return hit;
	}
	if (ecs.hasComponent<rigkit::ecs::CRelationship>(hit)) {
		const auto parentEntity = ecs.getComponent<rigkit::ecs::CRelationship>(hit).parent;
		if (parentEntity != entt::null && ecs.hasComponent<CPartyPopper>(parentEntity)) {
			return parentEntity;
		}
	}
	return entt::null;
}

bool viewportRay(rigkit::MEcs& ecs, int viewportW, int viewportH, float mouseX, float mouseY,
				 glm::vec3& orig, glm::vec3& dir) {
	if (viewportW <= 0 || viewportH <= 0) {
		return false;
	}
	rigkit::ecs::SHierarchy(ecs);
	entt::entity cam = entt::null;
	for (auto entity : ecs.view<rigkit::ecs::CTransform, rigkit::ecs::CCamera>()) {
		if (ecs.getComponent<rigkit::ecs::CCamera>(entity).active) {
			cam = entity;
			break;
		}
	}
	if (cam == entt::null) {
		return false;
	}
	const auto& camera = ecs.getComponent<rigkit::ecs::CCamera>(cam);
	const auto& camXf = ecs.getComponent<rigkit::ecs::CTransform>(cam);
	const float aspect = static_cast<float>(viewportW) / static_cast<float>(viewportH);
	const glm::mat4 view = rigkit::ecs::CCamera::viewMatrix(camXf);
	const glm::mat4 proj = camera.projectionMatrix(aspect);
	const glm::mat4 invVP = glm::inverse(proj * view);
	const float ndcX = (2.0f * mouseX) / static_cast<float>(viewportW) - 1.0f;
	const float ndcY = 1.0f - (2.0f * mouseY) / static_cast<float>(viewportH);
	const glm::vec4 nearH = invVP * glm::vec4(ndcX, ndcY, -1.0f, 1.0f);
	const glm::vec4 farH = invVP * glm::vec4(ndcX, ndcY, 1.0f, 1.0f);
	if (std::fabs(nearH.w) < 1e-8f || std::fabs(farH.w) < 1e-8f) {
		return false;
	}
	const glm::vec3 nearP = glm::vec3(nearH) / nearH.w;
	const glm::vec3 farP = glm::vec3(farH) / farH.w;
	orig = nearP;
	dir = glm::normalize(farP - nearP);
	return true;
}

bool groundHit(const glm::vec3& orig, const glm::vec3& dir, glm::vec3& out) {
	if (std::fabs(dir.y) < 1e-5f) {
		return false;
	}
	const float t = -orig.y / dir.y;
	if (t < 0.02f) {
		return false;
	}
	out = orig + dir * t;
	return true;
}

entt::entity spawnPresent(rigkit::MEcs& ecs, const glm::vec3& position, float r, float g, float b,
						  const std::string& name) {
	auto box = makeBox(ecs, name, position + glm::vec3{0.f, 0.28f, 0.f}, {0.56f, 0.56f, 0.56f},
					   rig::fill(r, g, b));
	auto ribbonV = makeBox(ecs, name + "-ribbon-v", {0.f, 0.f, 0.f}, {0.12f, 0.58f, 0.58f},
						   rig::fill(0.95f, 0.82f, 0.28f));
	auto ribbonH = makeBox(ecs, name + "-ribbon-h", {0.f, 0.f, 0.f}, {0.58f, 0.12f, 0.58f},
						   rig::fill(0.95f, 0.82f, 0.28f));
	parent(ecs, ribbonV, box);
	parent(ecs, ribbonH, box);
	attachSpawn(ecs, box, "present", {});
	return box;
}

entt::entity spawnPopper(rigkit::MEcs& ecs, const glm::vec3& position, const std::string& name) {
	auto body = makeBox(ecs, name, position + glm::vec3{0.f, 0.22f, 0.f}, {0.16f, 0.44f, 0.16f},
						rig::fill(0.92f, 0.22f, 0.28f));
	auto cap = makeBox(ecs, name + "-cap", {0.f, 0.28f, 0.f}, {0.2f, 0.1f, 0.2f},
					   rig::fill(0.98f, 0.78f, 0.22f));
	parent(ecs, cap, body);

	auto wire = makeLineMesh(ecs, name + "-wire", {{0.f, 0.f, 0.f}, {0.f, -0.85f, 0.f}},
							 rigkit::ecs::CMesh::Mode::LineStrip,
							 rig::stroke(0.95f, 0.95f, 0.9f, 1.f, 2.f));
	place(ecs, wire, {0.f, -0.22f, 0.f});
	parent(ecs, wire, body);
	rigkit::ecs::CRenderVisibility vis;
	vis.visible = true;
	ecs.addComponent(wire, vis);

	auto emitter = ecs.createEntity(name + "-confetti");
	rigkit::ecs::CTransform emXf;
	emXf.position = {0.f, 0.28f, 0.f};
	ecs.addComponent(emitter, emXf);
	parent(ecs, emitter, body);
	rigkit::ecs::CParticleEmitter em;
	em.emitting = true;
	em.rate = 0.f;
	em.lifetime = 1.6f;
	em.maxParticles = 280;
	em.hasGravity = true;
	em.gravity = {0.f, -4.2f, 0.f};
	em.damping = 0.18f;
	em.burstCount = 220;
	em.burstCooldown = 0.2f;
	em.speed = 5.4f;
	em.speedSpread = 2.1f;
	em.shape = rigkit::ecs::CParticleEmitter::Shape::Cone;
	em.shapeSize = {0.22f, 0.7f, 0.22f};
	em.startSize = 0.09f;
	em.endSize = 0.03f;
	em.sprite = rigkit::ecs::CParticleEmitter::Sprite::Spark;
	em.align = rigkit::ecs::CParticleEmitter::Align::Velocity;
	em.stretch = 1.6f;
	em.spin = 4.f;
	em.spinSpread = 6.f;
	em.startRgba[0] = 1.f;
	em.startRgba[1] = 0.35f;
	em.startRgba[2] = 0.55f;
	em.startRgba[3] = 1.f;
	em.midRgba[0] = 0.25f;
	em.midRgba[1] = 0.85f;
	em.midRgba[2] = 1.f;
	em.midRgba[3] = 1.f;
	em.colorSpread = 0.85f;
	em.endRgba[0] = 1.f;
	em.endRgba[1] = 0.9f;
	em.endRgba[2] = 0.25f;
	em.endRgba[3] = 0.f;
	ecs.addComponent(emitter, em);

	CPartyPopper pop;
	pop.wire = wire;
	pop.emitter = emitter;
	ecs.addComponent(body, pop);
	attachSpawn(ecs, body, "popper", {});
	return body;
}

entt::entity spawnLoaded(rigkit::MEcs& ecs, const std::string& path, const glm::vec3& position,
						 const std::string& name, std::string* error) {
	entt::entity entity = entt::null;
	std::string loadError;
	if (rigkit::assimp::isSupportedPath(path)) {
		rigkit::assimp::IoResult io;
		entity = rigkit::assimp::makeMeshFromFile(ecs, path, {}, name, &io);
		if (!io.ok) {
			loadError = io.error;
			entity = entt::null;
		}
	}
	if (entity == entt::null) {
		rigkit::obj::IoResult io;
		entity = rigkit::obj::makeMeshFromFile(ecs, path, {}, name, &io);
		if (!io.ok) {
			loadError = io.error.empty() ? loadError : io.error;
			entity = entt::null;
		}
	}
	if (entity == entt::null) {
		if (error) {
			*error = loadError.empty() ? "could not load mesh" : loadError;
		}
		return entt::null;
	}
	if (ecs.hasComponent<rigkit::ecs::CTransform>(entity)) {
		ecs.getComponent<rigkit::ecs::CTransform>(entity).position = position;
	}
	attachSpawn(ecs, entity, "file", path);
	return entity;
}

std::vector<entt::entity> spawnedModels(rigkit::MEcs& ecs) {
	std::vector<entt::entity> out;
	for (auto entity : ecs.view<CPartySpawn>()) {
		out.push_back(entity);
	}
	return out;
}

entt::entity spawnWalker(rigkit::MEcs& ecs, const glm::vec3& position, const std::string& name,
						 CPartyWalker::Pad pad) {
	const bool primary = pad == CPartyWalker::Pad::Primary;
	auto body = makeBox(ecs, name, position + glm::vec3{0.f, 0.55f, 0.f}, {0.42f, 1.1f, 0.32f},
						primary ? rig::fill(0.18f, 0.42f, 0.78f) : rig::fill(0.86f, 0.38f, 0.16f));
	auto head = makeBox(ecs, name + "-head", {0.f, 0.78f, 0.f}, {0.28f, 0.28f, 0.28f},
						rig::fill(0.92f, 0.78f, 0.62f));
	parent(ecs, head, body);
	CPartyWalker walk;
	walk.pad = pad;
	walk.cameraLead = primary;
	ecs.addComponent(body, walk);
	attachSpawn(ecs, body, "walker", {});
	applyWalkerPose(ecs);
	return body;
}

std::string nextSpawnName(rigkit::MEcs& ecs, const char* prefix) {
	for (int i = 1; i < 1000; ++i) {
		std::string name = std::string(prefix) + "-" + std::to_string(i);
		if (ecs.findEntity(name) == entt::null) {
			return name;
		}
	}
	return std::string(prefix) + "-x";
}

void buildScene(rigkit::MEcs& ecs) {
	rigkit::sim::makeWorld(ecs, {0.f, -9.81f, 0.f}, 4, "party-world");
	auto floor = rigkit::sim::makePlane(ecs, {0.f, 1.f, 0.f}, 0.f, rig::fill(0.06f, 0.06f, 0.07f),
										"party-floor");
	(void)floor;

	spawnWalker(ecs, {0.f, 0.f, 0.f}, "walker", CPartyWalker::Pad::Primary);

	spawnPresent(ecs, {-1.4f, 0.f, -0.6f}, 0.78f, 0.12f, 0.16f, "present-red");
	spawnPresent(ecs, {1.5f, 0.f, -0.4f}, 0.12f, 0.48f, 0.22f, "present-green");
	spawnPresent(ecs, {0.2f, 0.f, -1.8f}, 0.18f, 0.28f, 0.72f, "present-blue");
	spawnPopper(ecs, {-0.7f, 0.f, 1.1f}, "popper-a");
	spawnPopper(ecs, {0.9f, 0.f, 1.2f}, "popper-b");

	auto cursorMesh =
		makeLineMesh(ecs, "party-cursor",
					 {{-0.18f, 0.f, 0.f},
					  {0.18f, 0.f, 0.f},
					  {0.f, -0.18f, 0.f},
					  {0.f, 0.18f, 0.f},
					  {0.f, 0.f, -0.18f},
					  {0.f, 0.f, 0.18f}},
					 rigkit::ecs::CMesh::Mode::Lines, rig::stroke(1.f, 0.92f, 0.35f, 1.f, 2.f));
	CPartyCursor cursor;
	cursor.position = {0.f, 0.02f, 0.4f};
	ecs.addComponent(cursorMesh, cursor);
	syncCursorMesh(ecs);

	auto camera = rig::makeCamera(ecs, {0.f, 2.2f, 3.6f}, true, "party-camera");
	(void)camera;
	auto light =
		rig::makeLight(ecs, {0.f, 0.f, 0.f}, rigkit::ecs::CLight::Type::Directional, "party-light");
	ecs.getComponent<rigkit::ecs::CTransform>(light).setEulerRadians({-0.95f, 0.45f, 0.f});
	auto& lightData = ecs.getComponent<rigkit::ecs::CLight>(light);
	lightData.banded = false;
	lightData.ambient = 0.18f;
	lightData.intensity = 1.05f;

	applyWalkerPose(ecs);
	followCamera(ecs);
}

} // namespace party
