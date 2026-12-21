#include "rendering/U_gladGlfw.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "rendering/TextureYOrigin.h"
#include "packs/rig3D/src/rig3D.h"
#include "packs/rigAnimComponent/src/rigAnimComponent.h"
#include "packs/rigAssimp/src/AssimpIO.h"
#include "packs/rigAssimp/src/rigAssimp.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigJolt/src/rigJolt.h"
#include "packs/rigPhysics/src/rigPhysics.h"
#include "packs/rigProject/src/ContractImport.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigProjectComponent/src/rigProjectComponent.h"
#include "packs/rigRender3D/src/rigRender3D.h"
#include "packs/rigSimComponent/src/rigSimComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "CAssetRef.h"
#include "CCamera.h"
#include "CLight.h"
#include "CMesh.h"
#include "COrbitDrive.h"
#include "CRelationship.h"
#include "CRigidbody.h"
#include "CSimJoint.h"
#include "CSimShape.h"
#include "CSimWorld.h"
#include "CTransform.h"
#include "rig/create.h"

#if defined(RIGKIT_HAS_RIGIMGUI)
#include "packs/rigImGui/src/rigImGui.h"
#endif

#include <glm/gtc/quaternion.hpp>
#include <cmath>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

namespace {

using rigkit::MEcs;
using rigkit::ecs::CSimJoint;
using rigkit::ecs::CTransform;

constexpr float kDt = 1.f / 60.f;

glm::vec3 worldPos(MEcs& ecs, entt::entity e) {
	return glm::vec3(ecs.getComponent<CTransform>(e).world[3]);
}

bool closeTo(const glm::vec3& a, const glm::vec3& b, float eps = 1e-3f) {
	return glm::length(a - b) <= eps;
}

CSimJoint* jointNamed(MEcs& ecs, const char* name) {
	const entt::entity e = ecs.findEntity(name);
	if (e == entt::null || !ecs.hasComponent<CSimJoint>(e)) {
		spdlog::error("joints smoke: no joint '{}'", name);
		return nullptr;
	}
	return &ecs.getComponent<CSimJoint>(e);
}

entt::entity bodyNamed(MEcs& ecs, const char* name) {
	const entt::entity e = ecs.findEntity(name);
	if (e == entt::null || !ecs.hasComponent<CTransform>(e)) {
		spdlog::error("joints smoke: no body '{}'", name);
		return entt::null;
	}
	return e;
}

bool hasMeshChild(MEcs& ecs, entt::entity body) {
	for (auto e : ecs.view<rigkit::ecs::CMesh, rigkit::ecs::CRelationship>()) {
		if (ecs.getComponent<rigkit::ecs::CRelationship>(e).parent == body) {
			return true;
		}
	}
	return false;
}

/// A camera and a light when the document brought none, then frame the meshes.
void dressStage(MEcs& ecs) {
	entt::entity cam = entt::null;
	for (auto e : ecs.view<rigkit::ecs::CCamera>()) {
		if (ecs.getComponent<rigkit::ecs::CCamera>(e).active) {
			cam = e;
			break;
		}
	}
	if (cam == entt::null) {
		cam = rig::makeOrbitCamera(ecs, {0.f, 0.3f, 0.f}, 3.f, 0.5f, true, "joints-camera");
		ecs.getComponent<rigkit::ecs::COrbitDrive>(cam).yaw = 0.7f;
		rig::orbitApply(ecs, cam);
	}
	if (ecs.view<rigkit::ecs::CLight>().begin() == ecs.view<rigkit::ecs::CLight>().end()) {
		auto light = rig::makeLight(ecs, {0.f, 0.f, 0.f}, rigkit::ecs::CLight::Type::Directional,
									"joints-light");
		ecs.getComponent<CTransform>(light).setEulerRadians({-0.9f, 0.35f, 0.f});
		auto& data = ecs.getComponent<rigkit::ecs::CLight>(light);
		data.banded = false;
		data.ambient = 0.3f;
	}
	if (ecs.hasComponent<rigkit::ecs::COrbitDrive>(cam)) {
		rig::orbitFrameMeshes(ecs, cam);
	}
}

} // namespace

JointsApp::~JointsApp() {
	rigkit::project::releasePackage(m_package);
}

void JointsApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	m_smoke = args.hasFlag("smoke");
	if (auto rig = args.getValue("rig")) {
		m_rigPath = *rig;
	} else if (!args.getPositionalArgs().empty()) {
		m_rigPath = args.getPositionalArgs().front();
	}
}

bool JointsApp::openDocument(const std::string& path) {
	namespace fs = std::filesystem;
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return false;
	}
	fs::path file(path.empty() ? "gantry.rig" : path);
	if (!file.is_absolute() && !fs::exists(file)) {
		const fs::path inData = fs::path(AppPaths::getDataDir()) / file;
		const fs::path besideExe = fs::path(AppPaths::getExecutableDir()) / file;
		file = fs::exists(inData) ? inData : besideExe;
	}
	rigkit::project::releasePackage(m_package);
	m_package = rigkit::project::openPackage(file.string());
	if (!m_package.ok) {
		spdlog::error("joints open: {} ({})",
					  m_package.error.empty() ? "package open failed" : m_package.error,
					  file.string());
		return false;
	}
	const auto result = rigkit::project::importContractFile(*ecs, m_package.rigPath);
	if (!result.ok) {
		spdlog::error("joints open: {} ({})", result.error.empty() ? "import failed" : result.error,
					  m_package.rigPath);
		return false;
	}
	for (auto e : ecs->view<rigkit::ecs::CAssetRef>()) {
		auto& ref = ecs->getComponent<rigkit::ecs::CAssetRef>(e);
		ref.path = rigkit::project::resolvePacketAssetPath(m_package.packetRoot, ref.path);
	}
	std::vector<std::string> errors;
	const int attached = rig::assimp::resolveModelRefs(*ecs, {}, &errors);
	for (const auto& line : errors) {
		spdlog::warn("joints open: {}", line);
	}
	int joints = 0;
	for (auto e : ecs->view<CSimJoint>()) {
		(void)e;
		++joints;
	}
	spdlog::info("joints open: '{}' entities={} models={} joints={}", file.string(),
				 result.entityCount, attached, joints);
	dressStage(*ecs);
	return true;
}

void JointsApp::setup() {
	m_engine->setClearColor(0.10f, 0.11f, 0.13f, 1.f);
	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigAnimComponent>();
	packs->registerPack<rigkit::rigProjectComponent>();
	packs->registerPack<rigkit::rigProject>();
	// Physics registers before rigSystems so SJointKinematics runs ahead of SHierarchy
	// and a dragged joint shows in the same frame.
	packs->registerPack<rigkit::rigSimComponent>();
	packs->registerPack<rigkit::rigPhysics>();
	packs->registerPack<rigkit::rigJolt>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rig3D>();
	packs->registerPack<rigkit::rigRender3D>();
	packs->registerPack<rigkit::rigAssimp>();
#if defined(RIGKIT_HAS_RIGIMGUI)
	if (!m_smoke) {
		packs->registerPack<rigkit::rigImGui>();
	}
#endif
	packs->initAll();
	packs->setupAll();

	if (auto* ui = m_engine->getUiManager()) {
		ui->setDockPassthroughCentral(true);
	}

	if (m_smoke) {
		m_smokeOk = runSmoke();
		spdlog::info(m_smokeOk ? "example-joints --smoke ok" : "example-joints --smoke failed");
		if (auto* win = m_engine->getWindow()) {
			glfwSetWindowShouldClose(win, GLFW_TRUE);
		}
		return;
	}
	if (!openDocument(m_rigPath)) {
		spdlog::error("joints: nothing to show");
		return;
	}
	spdlog::info("Joints: select y_axis / x_axis / z_axis in the hierarchy and drag Position "
				 "in Properties. Mouse: drag=orbit  Shift/Middle=pan  wheel=dolly");
}

bool JointsApp::runSmoke() {
	if (!openDocument(m_rigPath)) {
		return false;
	}
	return runKinematicSmoke() && runJoltSmoke();
}

bool JointsApp::runKinematicSmoke() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return false;
	}
	for (const char* body : {"base", "gantry", "carriage", "spindle", "lid"}) {
		const entt::entity e = bodyNamed(*ecs, body);
		if (e == entt::null || !hasMeshChild(*ecs, e)) {
			spdlog::error("joints smoke: body '{}' has no mesh child", body);
			return false;
		}
	}
	auto* y = jointNamed(*ecs, "y_axis");
	auto* x = jointNamed(*ecs, "x_axis");
	auto* z = jointNamed(*ecs, "z_axis");
	auto* hinge = jointNamed(*ecs, "lid_hinge");
	if (!y || !x || !z || !hinge) {
		return false;
	}
	const entt::entity spindle = bodyNamed(*ecs, "spindle");
	const entt::entity gantry = bodyNamed(*ecs, "gantry");
	const entt::entity lid = bodyNamed(*ecs, "lid");
	if (spindle == entt::null || gantry == entt::null || lid == entt::null) {
		return false;
	}

	ecs->updateSystems(kDt);
	const glm::vec3 spindle0 = worldPos(*ecs, spindle);
	const glm::vec3 gantry0 = worldPos(*ecs, gantry);
	const glm::vec3 lid0 = worldPos(*ecs, lid);

	y->position = 0.5f;
	x->position = 0.3f;
	z->position = -0.1f;
	ecs->updateSystems(kDt);
	const glm::vec3 wantSpindle = spindle0 + glm::vec3(0.3f, -0.1f, -0.5f);
	if (!closeTo(worldPos(*ecs, spindle), wantSpindle)) {
		const glm::vec3 got = worldPos(*ecs, spindle);
		spdlog::error("joints smoke: spindle at ({:.3f}, {:.3f}, {:.3f}), want ({:.3f}, {:.3f}, "
					  "{:.3f})",
					  got.x, got.y, got.z, wantSpindle.x, wantSpindle.y, wantSpindle.z);
		return false;
	}

	y->position = 5.f;
	ecs->updateSystems(kDt);
	if (std::fabs(y->position - y->max) > 1e-5f ||
		!closeTo(worldPos(*ecs, gantry), gantry0 + glm::vec3(0.f, 0.f, -y->max))) {
		spdlog::error("joints smoke: y_axis not clamped to max (position {:.3f})", y->position);
		return false;
	}

	hinge->position = 90.f;
	ecs->updateSystems(kDt);
	const glm::vec3 pivot = lid0 + hinge->anchor;
	const glm::quat turn = glm::angleAxis(glm::radians(90.f), glm::normalize(hinge->axis));
	const glm::vec3 wantLid = pivot + turn * (lid0 - pivot);
	if (!closeTo(worldPos(*ecs, lid), wantLid)) {
		const glm::vec3 got = worldPos(*ecs, lid);
		spdlog::error("joints smoke: lid at ({:.3f}, {:.3f}, {:.3f}), want ({:.3f}, {:.3f}, "
					  "{:.3f})",
					  got.x, got.y, got.z, wantLid.x, wantLid.y, wantLid.z);
		return false;
	}
	hinge->position = 200.f;
	ecs->updateSystems(kDt);
	if (std::fabs(hinge->position - hinge->max) > 1e-4f) {
		spdlog::error("joints smoke: lid_hinge not clamped to max (position {:.3f})",
					  hinge->position);
		return false;
	}
	spdlog::info("joints smoke: kinematic sliders and hinge ok");
	return true;
}

bool JointsApp::runJoltSmoke() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return false;
	}
	using rigkit::ecs::CRigidbody;
	using rigkit::ecs::CSimShape;

	ecs->addComponent(ecs->createEntity("jolt-world"), rigkit::ecs::CSimWorld{});

	auto makeBody = [&](const char* name, glm::vec3 at, glm::vec3 half, CRigidbody::BodyType type) {
		const entt::entity e = ecs->createEntity(name);
		CTransform xf;
		xf.position = at;
		ecs->addComponent(e, xf);
		CRigidbody rb;
		rb.bodyType = type;
		ecs->addComponent(e, rb);
		CSimShape shape;
		shape.kind = CSimShape::Kind::Box;
		shape.halfExtents = half;
		ecs->addComponent(e, shape);
		return e;
	};

	// Hinge pair: a static post and a bar that swings down about the post's top.
	const entt::entity post =
		makeBody("jolt-post", {0.f, 5.f, 0.f}, {0.1f, 0.1f, 0.1f}, CRigidbody::BodyType::Static);
	const entt::entity bar =
		makeBody("jolt-bar", {0.5f, 5.f, 0.f}, {0.5f, 0.05f, 0.05f}, CRigidbody::BodyType::Dynamic);
	{
		CSimJoint j;
		j.kind = CSimJoint::Kind::Hinge;
		j.a = bar;
		j.b = post;
		j.axis = {0.f, 0.f, 1.f};
		j.anchor = {-0.5f, 0.f, 0.f};
		j.hasMin = true;
		j.min = -90.f;
		j.hasMax = true;
		j.max = 0.f;
		ecs->addComponent(ecs->createEntity("jolt-hinge"), j);
	}

	// Slider pair: a static rail and a block that falls to the travel stop.
	const entt::entity rail =
		makeBody("jolt-rail", {3.f, 5.f, 0.f}, {0.1f, 0.1f, 0.1f}, CRigidbody::BodyType::Static);
	const entt::entity block =
		makeBody("jolt-block", {3.f, 5.f, 0.f}, {0.1f, 0.1f, 0.1f}, CRigidbody::BodyType::Dynamic);
	{
		CSimJoint j;
		j.kind = CSimJoint::Kind::Slider;
		j.a = block;
		j.b = rail;
		j.axis = {0.f, 1.f, 0.f};
		j.hasMin = true;
		j.min = -0.5f;
		j.hasMax = true;
		j.max = 0.f;
		ecs->addComponent(ecs->createEntity("jolt-slide"), j);
	}

	for (int i = 0; i < 180; ++i) {
		ecs->updateSystems(kDt);
	}

	const entt::entity hingeEntity = ecs->findEntity("jolt-hinge");
	const entt::entity slideEntity = ecs->findEntity("jolt-slide");
	const float angle = ecs->getComponent<CSimJoint>(hingeEntity).position;
	const float travel = ecs->getComponent<CSimJoint>(slideEntity).position;
	const glm::vec3 barAt = ecs->getComponent<CTransform>(bar).position;
	const glm::vec3 blockAt = ecs->getComponent<CTransform>(block).position;
	spdlog::info("joints smoke: jolt hinge {:.1f} deg, slider {:.3f}, bar y {:.3f}, block y {:.3f}",
				 angle, travel, barAt.y, blockAt.y);
	if (!std::isfinite(angle) || angle > -45.f || angle < -90.5f) {
		spdlog::error("joints smoke: jolt hinge did not swing down inside its limit ({:.2f})",
					  angle);
		return false;
	}
	if (!std::isfinite(travel) || travel > -0.4f || travel < -0.55f) {
		spdlog::error("joints smoke: jolt slider did not reach its stop ({:.3f})", travel);
		return false;
	}
	if (std::fabs(blockAt.x - 3.f) > 0.02f || std::fabs(blockAt.z) > 0.02f) {
		spdlog::error("joints smoke: jolt slider left its axis");
		return false;
	}
	return true;
}

void JointsApp::updateOrbitNav() {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr;
	if (!ecs || !win) {
		return;
	}
	entt::entity cam = entt::null;
	for (auto e : ecs->view<rigkit::ecs::CCamera, rigkit::ecs::COrbitDrive>()) {
		if (ecs->getComponent<rigkit::ecs::CCamera>(e).active) {
			cam = e;
			break;
		}
	}
	if (cam == entt::null) {
		return;
	}
	auto* ui = m_engine->getUiManager();
	const bool uiBlocks = ui && ui->wantCaptureMouse();

	double mx = 0.0;
	double my = 0.0;
	glfwGetCursorPos(win, &mx, &my);
	int winW = 0;
	int winH = 0;
	glfwGetWindowSize(win, &winW, &winH);
	const bool shift = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
					   glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
	const bool left = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
	const bool mid = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS;

	rig::OrbitNavFrame frame;
	frame.mouseX = static_cast<float>(mx);
	frame.mouseY = static_cast<float>(my);
	frame.viewW = static_cast<float>(winW);
	frame.viewH = static_cast<float>(winH);
	frame.presentOrigin = rigkit::TextureYOrigin::BottomLeft;
	frame.wheel = uiBlocks ? 0.f : m_engine->getScrollDelta().y;
	frame.blocked = uiBlocks;
	frame.pan = !uiBlocks && (mid || (left && shift));
	frame.orbit = !uiBlocks && left && !shift;
	rig::orbitNavigate(*ecs, cam, frame, m_orbitNav);
}

void JointsApp::update(float) {
	if (!m_smoke) {
		updateOrbitNav();
	}
}
