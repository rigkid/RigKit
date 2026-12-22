#include "BalloonScene.h"

#include "CBalloon.h"
#include "CBalloonWorld.h"
#include "CCamera.h"
#include "CDrawStyle.h"
#include "CLight.h"
#include "CMesh.h"
#include "COrbitDrive.h"
#include "CSimWind.h"
#include "CSimWorld.h"
#include "CTransform.h"
#include "MeshFaces.h"
#include "OrbitNav.h"
#include "SHierarchy.h"
#include "rig/create.h"
#include "simCreate.h"

#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

namespace balloon {
namespace {

constexpr float kFloorY = 0.f;
constexpr float kDespawnY = 6.4f;
constexpr float kMaxAge = 22.f;

const glm::vec3 kPalette[] = {
	{0.96f, 0.28f, 0.48f}, {0.22f, 0.72f, 1.00f}, {1.00f, 0.82f, 0.18f},
	{0.58f, 0.36f, 0.96f}, {0.22f, 0.90f, 0.52f}, {1.00f, 0.48f, 0.20f},
};

void fillBalloonMesh(rigkit::ecs::CMesh& mesh, float radius) {
	static constexpr float kProfile[][2] = {
		{0.00f, -1.16f}, {0.11f, -1.08f}, {0.05f, -0.96f}, {0.20f, -0.84f}, {0.58f, -0.48f},
		{0.86f, -0.08f}, {0.92f, 0.28f},  {0.78f, 0.62f},  {0.42f, 0.92f},	{0.00f, 1.06f},
	};
	constexpr int kRings = 10;
	constexpr int kSegs = 16;
	mesh.mode = rigkit::ecs::CMesh::Mode::Triangles;
	mesh.positions.clear();
	mesh.normals.clear();
	mesh.indices.clear();
	mesh.positions.reserve(static_cast<size_t>(kRings * kSegs));
	mesh.normals.reserve(static_cast<size_t>(kRings * kSegs));
	for (int r = 0; r < kRings; ++r) {
		const float pr = kProfile[r][0] * radius;
		const float py = kProfile[r][1] * radius;
		float ny = 0.f;
		if (r == 0) {
			ny = -1.f;
		} else if (r + 1 == kRings) {
			ny = 1.f;
		} else {
			ny = kProfile[r + 1][1] - kProfile[r - 1][1];
		}
		for (int s = 0; s < kSegs; ++s) {
			const float a = (static_cast<float>(s) / static_cast<float>(kSegs)) * 6.2831853f;
			const float cx = std::cos(a);
			const float cz = std::sin(a);
			mesh.positions.push_back({pr * cx, py, pr * cz});
			glm::vec3 n{cx * std::max(0.08f, kProfile[r][0]), ny * 0.35f,
						cz * std::max(0.08f, kProfile[r][0])};
			if (glm::length(n) < 1e-5f) {
				n = {0.f, ny >= 0.f ? 1.f : -1.f, 0.f};
			} else {
				n = glm::normalize(n);
			}
			mesh.normals.push_back(n);
		}
	}
	for (int r = 0; r + 1 < kRings; ++r) {
		for (int s = 0; s < kSegs; ++s) {
			const uint32_t i00 = static_cast<uint32_t>(r * kSegs + s);
			const uint32_t i10 = static_cast<uint32_t>(r * kSegs + (s + 1) % kSegs);
			const uint32_t i01 = static_cast<uint32_t>((r + 1) * kSegs + s);
			const uint32_t i11 = static_cast<uint32_t>((r + 1) * kSegs + (s + 1) % kSegs);
			mesh.indices.push_back(i00);
			mesh.indices.push_back(i01);
			mesh.indices.push_back(i10);
			mesh.indices.push_back(i10);
			mesh.indices.push_back(i01);
			mesh.indices.push_back(i11);
		}
	}
	mesh.revision = 0;
	rigkit::ecs::meshFinishFaces(mesh);
}

glm::quat alignUp(const glm::vec3& up) {
	const glm::vec3 from{0.f, 1.f, 0.f};
	const float d = glm::clamp(glm::dot(from, up), -1.f, 1.f);
	if (d > 0.9999f) {
		return glm::quat(1.f, 0.f, 0.f, 0.f);
	}
	if (d < -0.9999f) {
		return glm::angleAxis(3.14159265f, glm::vec3{1.f, 0.f, 0.f});
	}
	const glm::vec3 axis = glm::normalize(glm::cross(from, up));
	return glm::angleAxis(std::acos(d), axis);
}

glm::vec3 knotOf(const glm::vec3& center, float radius) {
	return center + glm::vec3{0.f, -1.08f * radius, 0.f};
}

void integrate(glm::vec3& pos, glm::vec3& prev, const glm::vec3& accel, float dt, float damp) {
	const glm::vec3 vel = (pos - prev) * damp;
	prev = pos;
	pos += vel + accel * (dt * dt);
}

void satisfy(glm::vec3& a, glm::vec3& b, float rest, float wa, float wb) {
	glm::vec3 d = b - a;
	const float len = glm::length(d);
	if (len < 1e-6f) {
		return;
	}
	const float corr = (len - rest) / len;
	a += d * (corr * wa);
	b -= d * (corr * wb);
}

void collideFloor(glm::vec3& p, float radius, float bounce) {
	const float minY = kFloorY + radius;
	if (p.y < minY) {
		p.y = minY + (minY - p.y) * bounce;
	}
}

glm::vec3 windAccel(rigkit::MEcs& ecs) {
	glm::vec3 w{0.f};
	for (auto e : ecs.view<rigkit::ecs::CSimWind>()) {
		const auto& wind = ecs.getComponent<rigkit::ecs::CSimWind>(e);
		w += wind.direction * wind.strength;
	}
	return w;
}

void writeRopeMesh(rigkit::MEcs& ecs, CBalloon& balloon) {
	if (balloon.rope == entt::null || !ecs.hasComponent<rigkit::ecs::CMesh>(balloon.rope)) {
		return;
	}
	auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(balloon.rope);
	++mesh.revision;
}

void cullOverflow(rigkit::MEcs& ecs) {
	const auto world = worldEntity(ecs);
	if (world == entt::null || !ecs.hasComponent<CBalloonWorld>(world)) {
		return;
	}
	const int cap = std::max(1, ecs.getComponent<CBalloonWorld>(world).maxBalloons);
	std::vector<entt::entity> balloons;
	for (auto e : ecs.view<CBalloon>()) {
		balloons.push_back(e);
	}
	if (static_cast<int>(balloons.size()) <= cap) {
		return;
	}
	std::sort(balloons.begin(), balloons.end(), [&](entt::entity a, entt::entity b) {
		return ecs.getComponent<CBalloon>(a).serial < ecs.getComponent<CBalloon>(b).serial;
	});
	const int drop = static_cast<int>(balloons.size()) - cap;
	for (int i = 0; i < drop; ++i) {
		auto& b = ecs.getComponent<CBalloon>(balloons[static_cast<size_t>(i)]);
		if (b.rope != entt::null) {
			ecs.destroyEntity(b.rope);
		}
		ecs.destroyEntity(balloons[static_cast<size_t>(i)]);
	}
}

} // namespace

void registerComponents(rigkit::MEcs& ecs) {
	ecs.registerComponent<CBalloonWorld>("BalloonWorld", true);
	ecs.registerComponent<CBalloon>("Balloon", true);
}

entt::entity find(rigkit::MEcs& ecs, const char* name) {
	return ecs.findEntity(name);
}

entt::entity worldEntity(rigkit::MEcs& ecs) {
	return find(ecs, "balloon-world");
}

entt::entity cameraEntity(rigkit::MEcs& ecs) {
	return find(ecs, "balloon-camera");
}

int balloonCount(rigkit::MEcs& ecs) {
	int n = 0;
	for (auto e : ecs.view<CBalloon>()) {
		(void)e;
		++n;
	}
	return n;
}

entt::entity spawnBalloon(rigkit::MEcs& ecs, const glm::vec3& at) {
	const auto world = worldEntity(ecs);
	if (world == entt::null || !ecs.hasComponent<CBalloonWorld>(world)) {
		return entt::null;
	}
	auto& scene = ecs.getComponent<CBalloonWorld>(world);
	const int serial = scene.spawnSerial++;
	const glm::vec3 color = kPalette[static_cast<size_t>(serial) % 6];
	const std::string name = "balloon-" + std::to_string(serial);
	const std::string ropeName = name + "-rope";

	auto body = ecs.createEntity(name);
	rigkit::ecs::CTransform xf;
	xf.position = at;
	ecs.addComponent(body, xf);
	rigkit::ecs::CMesh mesh;
	CBalloon balloon;
	balloon.radius = 0.26f + 0.03f * static_cast<float>(serial % 3);
	balloon.prev = at;
	balloon.phase = static_cast<float>(serial) * 0.7f;
	balloon.serial = serial;
	fillBalloonMesh(mesh, balloon.radius);
	ecs.addComponent(body, mesh);
	rigkit::ecs::CDrawStyle style = rig::fill(color.r, color.g, color.b, 0.58f);
	ecs.addComponent(body, style);

	auto rope = ecs.createEntity(ropeName);
	rigkit::ecs::CTransform ropeXf;
	ecs.addComponent(rope, ropeXf);
	rigkit::ecs::CMesh ropeMesh;
	ropeMesh.mode = rigkit::ecs::CMesh::Mode::LineStrip;
	const int segs = std::max(4, balloon.ropeSegments);
	balloon.ropeSegments = segs;
	ropeMesh.positions.resize(static_cast<size_t>(segs));
	balloon.ropePrev.resize(static_cast<size_t>(segs));
	const glm::vec3 knot = knotOf(at, balloon.radius);
	const float rest = balloon.ropeLength / static_cast<float>(segs - 1);
	for (int i = 0; i < segs; ++i) {
		const glm::vec3 p = knot + glm::vec3{0.f, -rest * static_cast<float>(i), 0.f};
		ropeMesh.positions[static_cast<size_t>(i)] = p;
		balloon.ropePrev[static_cast<size_t>(i)] = p;
	}
	ecs.addComponent(rope, ropeMesh);
	ecs.addComponent(rope, rig::stroke(0.92f, 0.90f, 0.78f, 0.92f, 2.2f));
	balloon.rope = rope;
	ecs.addComponent(body, balloon);
	cullOverflow(ecs);
	return ecs.findEntity(name);
}

void stepBalloons(rigkit::MEcs& ecs, float dt) {
	dt = std::clamp(dt, 0.f, 0.05f);
	if (dt <= 1e-6f) {
		return;
	}
	rigkit::ecs::SHierarchy(ecs);
	const glm::vec3 wind = windAccel(ecs);
	std::vector<entt::entity> live;
	for (auto e : ecs.view<CBalloon, rigkit::ecs::CTransform>()) {
		live.push_back(e);
	}

	for (auto entity : live) {
		auto& balloon = ecs.getComponent<CBalloon>(entity);
		auto& xf = ecs.getComponent<rigkit::ecs::CTransform>(entity);
		balloon.age += dt;
		const float damp = std::clamp(1.f - balloon.drag, 0.82f, 0.995f);
		const glm::vec3 wobble{std::sin(balloon.age * 1.7f + balloon.phase) * 0.55f, 0.f,
							   std::cos(balloon.age * 1.25f + balloon.phase) * 0.55f};
		const glm::vec3 accel{wind.x * 0.35f + wobble.x, balloon.buoyancy,
							  wind.z * 0.35f + wobble.z};
		integrate(xf.position, balloon.prev, accel, dt, damp);

		if (balloon.rope != entt::null && ecs.hasComponent<rigkit::ecs::CMesh>(balloon.rope)) {
			auto& rope = ecs.getComponent<rigkit::ecs::CMesh>(balloon.rope);
			const int n = static_cast<int>(rope.positions.size());
			if (static_cast<int>(balloon.ropePrev.size()) != n) {
				balloon.ropePrev = rope.positions;
			}
			const glm::vec3 ropeAccel = wind * 1.15f + glm::vec3{0.f, -6.4f, 0.f};
			for (int i = 1; i < n; ++i) {
				integrate(rope.positions[static_cast<size_t>(i)],
						  balloon.ropePrev[static_cast<size_t>(i)], ropeAccel, dt, 0.972f);
			}
			const float rest = balloon.ropeLength / static_cast<float>(std::max(1, n - 1));
			for (int iter = 0; iter < 10; ++iter) {
				rope.positions[0] = knotOf(xf.position, balloon.radius);
				balloon.ropePrev[0] = rope.positions[0];
				for (int i = 0; i + 1 < n; ++i) {
					const float wa = (i == 0) ? 0.f : 0.5f;
					const float wb = 0.5f;
					satisfy(rope.positions[static_cast<size_t>(i)],
							rope.positions[static_cast<size_t>(i + 1)], rest, wa,
							i + 1 == n ? 1.f : wb);
				}
				rope.positions[0] = knotOf(xf.position, balloon.radius);
				for (int i = 1; i < n; ++i) {
					collideFloor(rope.positions[static_cast<size_t>(i)], 0.025f, 0.12f);
				}
			}
			writeRopeMesh(ecs, balloon);
			if (n >= 2) {
				glm::vec3 up = xf.position - rope.positions[1];
				if (glm::length(up) > 1e-4f) {
					xf.setRotationQuat(alignUp(glm::normalize(up)));
				}
			}
		}

		collideFloor(xf.position, balloon.radius, 0.28f);
	}

	for (size_t i = 0; i < live.size(); ++i) {
		if (!ecs.hasComponent<CBalloon>(live[i]) ||
			!ecs.hasComponent<rigkit::ecs::CTransform>(live[i])) {
			continue;
		}
		for (size_t j = i + 1; j < live.size(); ++j) {
			if (!ecs.hasComponent<CBalloon>(live[j]) ||
				!ecs.hasComponent<rigkit::ecs::CTransform>(live[j])) {
				continue;
			}
			auto& a = ecs.getComponent<rigkit::ecs::CTransform>(live[i]);
			auto& b = ecs.getComponent<rigkit::ecs::CTransform>(live[j]);
			const float ra = ecs.getComponent<CBalloon>(live[i]).radius;
			const float rb = ecs.getComponent<CBalloon>(live[j]).radius;
			glm::vec3 d = b.position - a.position;
			const float dist = glm::length(d);
			const float minD = ra + rb;
			if (dist < 1e-5f || dist >= minD) {
				continue;
			}
			d /= dist;
			const float push = (minD - dist) * 0.5f;
			a.position -= d * push;
			b.position += d * push;
		}
	}

	std::vector<entt::entity> dead;
	for (auto entity : live) {
		if (!ecs.hasComponent<CBalloon>(entity) ||
			!ecs.hasComponent<rigkit::ecs::CTransform>(entity)) {
			continue;
		}
		const auto& balloon = ecs.getComponent<CBalloon>(entity);
		const auto& xf = ecs.getComponent<rigkit::ecs::CTransform>(entity);
		if (balloon.age > kMaxAge || xf.position.y > kDespawnY) {
			dead.push_back(entity);
		}
	}
	for (auto entity : dead) {
		auto& balloon = ecs.getComponent<CBalloon>(entity);
		if (balloon.rope != entt::null) {
			ecs.destroyEntity(balloon.rope);
		}
		ecs.destroyEntity(entity);
	}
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

bool planeHit(const glm::vec3& orig, const glm::vec3& dir, float y, glm::vec3& out) {
	if (std::fabs(dir.y) < 1e-5f) {
		return false;
	}
	const float t = (y - orig.y) / dir.y;
	if (t < 0.02f) {
		return false;
	}
	out = orig + dir * t;
	return true;
}

void buildScene(rigkit::MEcs& ecs) {
	rigkit::sim::makeWorld(ecs, {0.f, -2.4f, 0.f}, 4, "sim-world");
	rigkit::sim::makeWind(ecs, {0.35f, 0.f, 0.12f}, 1.1f, "balloon-wind");

	auto world = ecs.createEntity("balloon-world");
	ecs.addComponent(world, CBalloonWorld{});
	ecs.addComponent(world, rigkit::ecs::CTransform{});

	rig::makeMeshGrid(ecs, 8, kFloorY, rig::stroke(0.42f, 0.46f, 0.55f, 1.f, 1.4f),
					  "balloon-floor");

	auto camera = rig::makeOrbitCamera(ecs, {0.f, 0.5f, 0.f}, 5.6f, 0.36f, true, "balloon-camera");
	rig::orbitApply(ecs, camera);

	auto light = rig::makeLight(ecs, {0.f, 0.f, 0.f}, rigkit::ecs::CLight::Type::Directional,
								"balloon-light");
	ecs.getComponent<rigkit::ecs::CTransform>(light).setEulerRadians({-0.85f, 0.4f, 0.f});
	auto& lightData = ecs.getComponent<rigkit::ecs::CLight>(light);
	lightData.banded = false;
	lightData.ambient = 0.28f;
	lightData.intensity = 1.12f;
}

} // namespace balloon
