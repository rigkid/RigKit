#include "rendering/U_gladGlfw.h"
#include "app.h"

#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "rendering/TextureYOrigin.h"
#include "packs/rig3D/src/rig3D.h"
#include "packs/rigAnimComponent/src/rigAnimComponent.h"
#include "packs/rigAssimp/src/rigAssimp.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigJolt/src/rigJolt.h"
#include "packs/rigPhysics/src/rigPhysics.h"
#include "packs/rigProject/src/ContractImport.h"
#include "packs/rigProject/src/Rigz.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigProjectComponent/src/rigProjectComponent.h"
#include "packs/rigPython/src/rigPython.h"
#include "packs/rigRender3D/src/rigRender3D.h"
#include "packs/rigSimComponent/src/rigSimComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "CAnimClip.h"
#include "CAnimSkin.h"
#include "CAnimTrack.h"
#include "CAssetRef.h"
#include "CCamera.h"
#include "CInstance.h"
#include "CLight.h"
#include "CMesh.h"
#include "COrbitDrive.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CRenderVisibility.h"
#include "CTransform.h"
#include "OrbitNav.h"
#include "StageBindings.h"
#include "StageProp.h"
#include "StageScene.h"
#include "SurfacePass.h"

#include <cmath>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <string>

#if STAGE_WITH_EDITOR
#include <imgui.h>
#include <imgui_internal.h>

#include "packs/rigImGui/src/EntityPick.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigMeshEdit/src/MeshGizmo.h"
#include "packs/rigMeshEdit/src/MeshPick.h"
#include "packs/rigMeshEdit/src/rigMeshEdit.h"
#include "CFaceSelection.h"
#include "CVertexSelection.h"
#include "StageMaterialWindow.h"
#endif

StageApp::~StageApp() {
	rigkit::project::releasePackage(m_package);
}

void StageApp::onUiAttached() {
#if STAGE_WITH_EDITOR
	m_mui = rigkit::rigImGui::mui(m_engine);
#else
	m_mui = nullptr;
#endif
}

void StageApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
	if (args.hasFlag("play")) {
		m_play = true;
	}
	if (args.hasFlag("present")) {
		m_present = true;
		m_play = true;
	}
	if (auto open = args.getValue("open")) {
		m_openPath = *open;
	} else if (!args.getPositionalArgs().empty()) {
		const std::string& first = args.getPositionalArgs().front();
		if (first.size() > 4 &&
			(first.ends_with(".rig") || first.ends_with(".rigz") || first.ends_with(".json"))) {
			m_openPath = first;
		}
	}
}

#if STAGE_WITH_EDITOR
namespace {

void dockEditor(rigkit::Mui* mui) {
	mui->setDockPassthroughCentral(true);
	mui->setGizmoOp(rigkit::Mui::GizmoOp::Translate);
	if (auto* wm = mui->getWindowManager()) {
		wm->hideWindow("Texture Paint");
		wm->createWindow<stage::StageMaterialWindow>();
	}
	mui->setDockLayoutBuilder([mui](ImGuiID dockspaceId) {
		ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
		if (!node || node->IsSplitNode()) {
			mui->setDockLayoutBuilder(nullptr);
			return;
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::DockBuilderRemoveNode(dockspaceId);
		ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);
		ImGuiID right = 0, center = 0;
		ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Right, 0.28f, &right, &center);
		ImGui::DockBuilderDockWindow("Materials", right);
		ImGui::DockBuilderDockWindow("Mesh Edit", right);
		ImGui::DockBuilderDockWindow("Properties", right);
		ImGui::DockBuilderFinish(dockspaceId);
		mui->setDockLayoutBuilder(nullptr);
	});
}

} // namespace
#endif

bool StageApp::runSmoke() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		spdlog::error("stage smoke: no ECS");
		return false;
	}

	const char* actors[] = {"stage-world", "stage-ground", "stage-wind",  "stage-cloth",
							"ball",		   "stage-camera", "stage-light", "drop",
							"play",		   "prop",		   "prop-multi"};
	for (const char* name : actors) {
		if (stage::find(*ecs, name) == entt::null) {
			spdlog::error("stage smoke: missing {}", name);
			return false;
		}
	}

	const auto camera = stage::find(*ecs, "stage-camera");
	if (!ecs->hasComponent<rigkit::ecs::COrbitDrive>(camera)) {
		spdlog::error("stage smoke: stage-camera has no COrbitDrive");
		return false;
	}
	if (stage::find(*ecs, "pbr-m0-r0") == entt::null ||
		stage::find(*ecs, "pbr-m4-r4") == entt::null) {
		spdlog::error("stage smoke: PBR material grid missing");
		return false;
	}

	const auto& mesh = ecs->getComponent<rigkit::ecs::CMesh>(stage::find(*ecs, "prop"));
	if (mesh.positions.size() < 3) {
		spdlog::error("stage smoke: prop has {} positions", mesh.positions.size());
		return false;
	}
	if (mesh.texcoords.size() != mesh.positions.size()) {
		spdlog::error("stage smoke: prop UVs {} positions {}", mesh.texcoords.size(),
					  mesh.positions.size());
		return false;
	}
	if (mesh.normals.size() != mesh.positions.size()) {
		spdlog::error("stage smoke: prop normals {} positions {}", mesh.normals.size(),
					  mesh.positions.size());
		return false;
	}
	const auto prop = stage::find(*ecs, "prop");
	if (!ecs->hasComponent<rigkit::ecs::CRenderMaterial>(prop)) {
		spdlog::error("stage smoke: prop has no material");
		return false;
	}
	const auto& propMat = ecs->getComponent<rigkit::ecs::CRenderMaterial>(prop);
	if (std::abs(propMat.roughness - 0.6f) > 0.02f || std::abs(propMat.albedoG - 0.75f) > 0.02f) {
		spdlog::error("stage smoke: prop material albedo {:.2f} roughness {:.2f}", propMat.albedoG,
					  propMat.roughness);
		return false;
	}
	if (propMat.albedoMap == entt::null ||
		!ecs->hasComponent<rigkit::ecs::CAssetRef>(propMat.albedoMap) ||
		ecs->getComponent<rigkit::ecs::CAssetRef>(propMat.albedoMap).path.find("checker.png") ==
			std::string::npos) {
		spdlog::error("stage smoke: prop albedo is not checker.png");
		return false;
	}
	if (stage::rigidbodyCount(*ecs) != 1) {
		spdlog::error("stage smoke: expected 1 rigidbody before the script, have {}",
					  stage::rigidbodyCount(*ecs));
		return false;
	}

	const auto cloth = stage::find(*ecs, "stage-cloth");
	const auto clothBefore = ecs->getComponent<rigkit::ecs::CMesh>(cloth).positions;
	glm::vec3 ballBefore{0.f};
	if (!stage::positionOf(*ecs, stage::find(*ecs, "ball"), ballBefore)) {
		spdlog::error("stage smoke: ball has no pose");
		return false;
	}

	if (!m_python) {
		spdlog::error("stage smoke: no Python host");
		return false;
	}
	std::string err;
	if (!stage::install(*m_python, ecs, &err)) {
		spdlog::error("stage smoke: {}", err);
		return false;
	}

	constexpr int kSteps = 120;
	constexpr float kDt = 1.f / 60.f;
	for (int i = 0; i < kSteps; ++i) {
		if (!stage::runScripts(*ecs, *m_python, kDt, &err)) {
			spdlog::error("stage smoke: {}", err);
			return false;
		}
		ecs->updateSystems(kDt);
	}

	glm::vec3 ballAfter{0.f};
	stage::positionOf(*ecs, stage::find(*ecs, "ball"), ballAfter);
	if (!(ballAfter.y < ballBefore.y - 0.5f && ballAfter.y > 0.1f && ballAfter.y < 1.2f)) {
		spdlog::error("stage smoke: ball y {:.3f} to {:.3f}", ballBefore.y, ballAfter.y);
		return false;
	}

	const auto& clothAfter = ecs->getComponent<rigkit::ecs::CMesh>(cloth).positions;
	if (clothAfter.size() != clothBefore.size() || clothAfter.empty()) {
		spdlog::error("stage smoke: cloth vertex count changed");
		return false;
	}
	float clothMove = 0.f;
	for (size_t i = 0; i < clothAfter.size(); ++i) {
		clothMove = std::max(clothMove, glm::length(clothAfter[i] - clothBefore[i]));
	}
	if (clothMove < 0.02f) {
		spdlog::error("stage smoke: cloth did not move ({:.4f})", clothMove);
		return false;
	}

	glm::vec3 marker{0.f};
	if (stage::find(*ecs, "marker") == entt::null ||
		!stage::positionOf(*ecs, stage::find(*ecs, "marker"), marker) || marker.x < 0.2f) {
		spdlog::error("stage smoke: marker missing or unmoved");
		return false;
	}
	if (stage::find(*ecs, "temp") != entt::null) {
		spdlog::error("stage smoke: temp entity survived destroy");
		return false;
	}
	if (stage::rigidbodyCount(*ecs) != 2) {
		spdlog::error("stage smoke: expected ball + spawned drop, have {} rigidbodies",
					  stage::rigidbodyCount(*ecs));
		return false;
	}

	spdlog::info("stage smoke: ball y {:.3f}, cloth move {:.3f}, marker x {:.3f}", ballAfter.y,
				 clothMove, marker.x);
	return true;
}

bool StageApp::openDocument(const std::string& path) {
	auto* ecs = m_engine->getECSManager();
	if (!ecs || !m_document) {
		spdlog::error("stage open: missing ECS or rigProject");
		return false;
	}
	rigkit::project::releasePackage(m_package);
	m_package = rigkit::project::openPackage(path);
	if (!m_package.ok) {
		spdlog::error("stage open: {} ({})",
					  m_package.error.empty() ? "package open failed" : m_package.error, path);
		return false;
	}
	const auto result = rigkit::project::importContractFile(*ecs, m_package.rigPath);
	if (!result.ok) {
		spdlog::error("stage open: {} ({})", result.error.empty() ? "import failed" : result.error,
					  m_package.rigPath);
		rigkit::project::releasePackage(m_package);
		return false;
	}
	for (auto entity : ecs->view<rigkit::ecs::CAssetRef>()) {
		auto& ref = ecs->getComponent<rigkit::ecs::CAssetRef>(entity);
		ref.path = rigkit::project::resolvePacketAssetPath(m_package.packetRoot, ref.path);
		std::error_code ec;
		if (!ref.path.empty() && !std::filesystem::exists(ref.path, ec)) {
			const auto underData = std::filesystem::path(rigkit::appPaths::getDataDir()) / ref.path;
			if (std::filesystem::exists(underData, ec)) {
				ref.path = underData.string();
			}
		}
	}
	stage::prepareOpenedDocument(*ecs);
	spdlog::info("stage open: '{}' entities={} geometry={}", path, result.entityCount,
				 result.geometryCount);
	return true;
}

bool StageApp::runOpenSmoke() {
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		spdlog::error("stage open smoke: no ECS");
		return false;
	}

	int meshCount = 0;
	entt::entity meshEntity = entt::null;
	for (auto entity : ecs->view<rigkit::ecs::CMesh>()) {
		++meshCount;
		if (meshEntity == entt::null ||
			(!ecs->hasComponent<rigkit::ecs::CRenderMaterial>(meshEntity) &&
			 ecs->hasComponent<rigkit::ecs::CRenderMaterial>(entity))) {
			meshEntity = entity;
		}
	}
	if (meshCount < 1 || meshEntity == entt::null) {
		spdlog::error("stage open smoke: expected a mesh");
		return false;
	}
	const auto& mesh = ecs->getComponent<rigkit::ecs::CMesh>(meshEntity);
	if (mesh.positions.size() < 3) {
		spdlog::error("stage open smoke: mesh has {} positions", mesh.positions.size());
		return false;
	}
	if (!ecs->hasComponent<rigkit::ecs::CRenderMaterial>(meshEntity)) {
		spdlog::error("stage open smoke: mesh has no material");
		return false;
	}

	int activeCameras = 0;
	entt::entity activeCam = entt::null;
	for (auto entity : ecs->view<rigkit::ecs::CCamera>()) {
		if (ecs->getComponent<rigkit::ecs::CCamera>(entity).active) {
			++activeCameras;
			activeCam = entity;
		}
	}
	if (activeCameras < 1) {
		spdlog::error("stage open smoke: no active camera");
		return false;
	}
	if (activeCam == entt::null || !ecs->hasComponent<rigkit::ecs::COrbitDrive>(activeCam)) {
		spdlog::error("stage open smoke: active camera has no COrbitDrive");
		return false;
	}

	int enabledLights = 0;
	int enabledDirectional = 0;
	int enabledPoint = 0;
	entt::entity keptLight = entt::null;
	for (auto entity : ecs->view<rigkit::ecs::CLight, rigkit::ecs::CTransform>()) {
		const auto& light = ecs->getComponent<rigkit::ecs::CLight>(entity);
		if (!light.enabled) {
			continue;
		}
		++enabledLights;
		keptLight = entity;
		if (light.type == rigkit::ecs::CLight::Type::Directional) {
			++enabledDirectional;
		} else if (light.type == rigkit::ecs::CLight::Type::Point) {
			++enabledPoint;
		}
	}
	if (enabledLights != 1 || keptLight == entt::null) {
		spdlog::error("stage open smoke: expected one enabled light (have {})", enabledLights);
		return false;
	}
	if (enabledDirectional == 1) {
		const auto& sunXf = ecs->getComponent<rigkit::ecs::CTransform>(keptLight);
		if (std::fabs(sunXf.rotation.x - (-0.4226f)) > 0.01f ||
			std::fabs(sunXf.rotation.w - 0.9063f) > 0.01f) {
			spdlog::error("stage open smoke: sun rotation stomped ({:.4f}, {:.4f}, {:.4f}, {:.4f})",
						  sunXf.rotation.x, sunXf.rotation.y, sunXf.rotation.z, sunXf.rotation.w);
			return false;
		}
	} else if (enabledPoint != 1 && ecs->getComponent<rigkit::ecs::CLight>(keptLight).type !=
										rigkit::ecs::CLight::Type::Spot) {
		spdlog::error("stage open smoke: expected directional, point, or spot light");
		return false;
	}

	int instanceCount = 0;
	for (auto entity : ecs->view<rigkit::ecs::CInstance>()) {
		const auto source = ecs->getComponent<rigkit::ecs::CInstance>(entity).source;
		if (!ecs->registry().valid(source) || !ecs->hasComponent<rigkit::ecs::CMesh>(source)) {
			spdlog::error("stage open smoke: instance source missing mesh");
			return false;
		}
		++instanceCount;
	}

	int hiddenCount = 0;
	for (auto entity : ecs->view<rigkit::ecs::CRenderVisibility>()) {
		if (!ecs->getComponent<rigkit::ecs::CRenderVisibility>(entity).visible) {
			++hiddenCount;
		}
	}

	const auto& material = ecs->getComponent<rigkit::ecs::CRenderMaterial>(meshEntity);
	if (material.albedoMap != entt::null) {
		if (!ecs->registry().valid(material.albedoMap) ||
			!ecs->hasComponent<rigkit::ecs::CAssetRef>(material.albedoMap)) {
			spdlog::error("stage open smoke: albedoMap entity missing");
			return false;
		}
		const auto& href = ecs->getComponent<rigkit::ecs::CAssetRef>(material.albedoMap).path;
		if (href.empty() || !std::filesystem::exists(href)) {
			spdlog::error("stage open smoke: albedo file missing ({})", href);
			return false;
		}
	}

	const char* lightKind = "point";
	if (enabledDirectional) {
		lightKind = "directional";
	} else if (ecs->getComponent<rigkit::ecs::CLight>(keptLight).type ==
			   rigkit::ecs::CLight::Type::Spot) {
		lightKind = "spot";
	}
	spdlog::info("stage open smoke: mesh verts={} cameras={} light={} instances={} hidden={} "
				 "albedo={}",
				 mesh.positions.size(), activeCameras, lightKind, instanceCount, hiddenCount,
				 material.albedoMap != entt::null);

	if (m_openPath.find("skinned") != std::string::npos) {
		int skinCount = 0;
		for (auto entity : ecs->view<rigkit::ecs::CAnimSkin>()) {
			const auto& skin = ecs->getComponent<rigkit::ecs::CAnimSkin>(entity);
			if (skin.joints.size() < 2 || skin.inverseBind.size() < 32) {
				spdlog::error("stage open smoke: skin incomplete");
				return false;
			}
			++skinCount;
		}
		int clipCount = 0;
		for (auto entity : ecs->view<rigkit::ecs::CAnimClip>()) {
			(void)entity;
			++clipCount;
		}
		int trackCount = 0;
		for (auto entity : ecs->view<rigkit::ecs::CAnimTrack>()) {
			(void)entity;
			++trackCount;
		}
		if (skinCount < 1 || clipCount < 1 || trackCount < 1) {
			spdlog::error("stage open smoke: expected skin/clip/track (skin={} clip={} track={})",
						  skinCount, clipCount, trackCount);
			return false;
		}
		entt::entity tip = entt::null;
		for (auto entity : ecs->view<rigkit::ecs::CTransform>()) {
			if (ecs->entityName(entity) == "Tip") {
				tip = entity;
				break;
			}
		}
		if (tip == entt::null) {
			spdlog::error("stage open smoke: tip bone missing");
			return false;
		}
		const auto rot0 = ecs->getComponent<rigkit::ecs::CTransform>(tip).rotation;
		ecs->updateSystems(0.25f);
		ecs->updateSystems(0.25f);
		const auto rot1 = ecs->getComponent<rigkit::ecs::CTransform>(tip).rotation;
		if (std::fabs(rot1.z - rot0.z) < 1e-4f && std::fabs(rot1.w - rot0.w) < 1e-4f) {
			spdlog::error("stage open smoke: clip did not move tip");
			return false;
		}
		spdlog::info("stage open smoke: skin + clip playback ok");
	}

	if (m_openPath.find("hdri") != std::string::npos) {
		bool hdriOk = false;
		for (auto entity : ecs->view<rigkit::ecs::CRenderEnvironment>()) {
			const auto hdri = ecs->getComponent<rigkit::ecs::CRenderEnvironment>(entity).hdri;
			if (hdri == entt::null || !ecs->hasComponent<rigkit::ecs::CAssetRef>(hdri)) {
				continue;
			}
			const auto& href = ecs->getComponent<rigkit::ecs::CAssetRef>(hdri).path;
			if (!href.empty() && std::filesystem::exists(href)) {
				hdriOk = true;
				break;
			}
		}
		if (!hdriOk) {
			spdlog::error("stage open smoke: HDRI asset missing after open");
			return false;
		}
		spdlog::info("stage open smoke: HDRI path ok");
	}

	if (m_openPath.find("spot-light") != std::string::npos) {
		const auto& spot = ecs->getComponent<rigkit::ecs::CLight>(keptLight);
		if (spot.type != rigkit::ecs::CLight::Type::Spot) {
			spdlog::error("stage open smoke: expected spot light");
			return false;
		}
		if (spot.outerConeDegrees < spot.innerConeDegrees + 1.f || spot.range <= 0.f) {
			spdlog::error("stage open smoke: spot cone/range missing (inner={} outer={} range={})",
						  spot.innerConeDegrees, spot.outerConeDegrees, spot.range);
			return false;
		}
		spdlog::info("stage open smoke: spot cone ok (inner={} outer={} range={})",
					 spot.innerConeDegrees, spot.outerConeDegrees, spot.range);
	}

	// Phase 2: textured package also round-trips through a temp .rigz.
	if (m_openPath.find("textured") != std::string::npos && !m_package.temporary) {
		const std::string dest = rigkit::appPaths::joinPath(rigkit::appPaths::getExecutableDir(),
															"data/scenes/textured-smoke.rigz");
		std::string err;
		if (!rigkit::project::writeRigz(dest, m_package.rigPath, m_package.packetRoot, &err)) {
			spdlog::error("stage open smoke: writeRigz failed ({})", err);
			return false;
		}
		if (!openDocument(dest)) {
			spdlog::error("stage open smoke: reopen .rigz failed");
			return false;
		}
		bool albedoOk = false;
		for (auto entity : ecs->view<rigkit::ecs::CRenderMaterial>()) {
			const auto& mat = ecs->getComponent<rigkit::ecs::CRenderMaterial>(entity);
			if (mat.albedoMap == entt::null ||
				!ecs->hasComponent<rigkit::ecs::CAssetRef>(mat.albedoMap)) {
				continue;
			}
			const auto& href = ecs->getComponent<rigkit::ecs::CAssetRef>(mat.albedoMap).path;
			if (!href.empty() && std::filesystem::exists(href)) {
				albedoOk = true;
				break;
			}
		}
		if (!albedoOk) {
			spdlog::error("stage open smoke: .rigz albedo path missing after reopen");
			return false;
		}
		spdlog::info("stage open smoke: .rigz round-trip ok");
	}
	return true;
}

void StageApp::setup() {
	const bool opening = !m_openPath.empty();
	spdlog::info(opening   ? "Stage open"
				 : m_smoke ? "Stage smoke"
				 : m_play  ? "Stage play"
						   : "Stage editor");
	m_engine->setClearColor(0.10f, 0.11f, 0.13f, 1.f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigAnimComponent>();
	packs->registerPack<rigkit::rigProjectComponent>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rig3D>();
	packs->registerPack<rigkit::rigRender3D>();
	packs->registerPack<rigkit::rigSimComponent>();
	packs->registerPack<rigkit::rigPhysics>();
	packs->registerPack<rigkit::rigJolt>();
	packs->registerPack<rigkit::rigAssimp>();
	m_python = std::make_shared<rigkit::rigPython>();
	packs->registerPack(m_python);
#if STAGE_WITH_EDITOR
	if (!m_play && !m_smoke) {
		packs->registerPack<rigkit::rigImGui>();
		packs->registerPack<rigkit::rigMeshEdit>();
	}
#endif
	packs->initAll();
	packs->setupAll();
	m_document = packs->getPack<rigkit::rigProject>();

#if STAGE_WITH_EDITOR
	if (!m_play && !m_smoke) {
		m_mui = rigkit::rigImGui::mui(m_engine);
		if (m_mui) {
			dockEditor(m_mui);
		}
	}
#endif

	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	stage::registerComponents(*ecs);

	if (opening) {
		namespace fs = std::filesystem;
		fs::path path(m_openPath);
		if (!path.is_absolute()) {
			const fs::path besideExe = fs::path(rigkit::appPaths::getExecutableDir()) / m_openPath;
			const fs::path inData = fs::path(rigkit::appPaths::getDataDir()) / m_openPath;
			const fs::path inScenes =
				fs::path(rigkit::appPaths::getDataDir()) / "scenes" / path.filename();
			if (fs::exists(besideExe)) {
				path = besideExe;
			} else if (fs::exists(inData)) {
				path = inData;
			} else if (fs::exists(inScenes)) {
				path = inScenes;
			} else {
				path = besideExe;
			}
		}
		const bool opened = openDocument(path.string());
		if (m_smoke) {
			m_smokeOk = opened && runOpenSmoke();
			if (m_smokeOk) {
				spdlog::info("example-stage --open --smoke ok");
			} else {
				spdlog::error("example-stage --open --smoke failed");
			}
			if (auto* win = m_engine->getWindow()) {
				glfwSetWindowShouldClose(win, GLFW_TRUE);
			}
			return;
		}
		if (!opened) {
			m_smokeOk = false;
		}
		return;
	}

	stage::addFeatureActors(*ecs);

	std::string propError;
	const std::string propPath =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "meshes/prop.gltf");
	const bool propOk = stage::addProp(*ecs, propPath, &propError);
	if (!propOk) {
		spdlog::error("Stage prop: {}", propError);
	}
	std::string multiError;
	const std::string multiPath =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "meshes/prop-multi.gltf");
	const bool multiOk = stage::addMultiProp(*ecs, multiPath, &multiError);
	if (!multiOk) {
		spdlog::error("Stage multi prop: {}", multiError);
	}

	if (!m_smoke) {
		std::string err;
		if (m_python && !stage::install(*m_python, ecs, &err)) {
			spdlog::error("Stage Python: {}", err);
		}
		spdlog::info("Stage controls: click=select  drag=orbit  Shift/Middle=pan  "
					 "wheel/Ctrl+-=dolly  Space=drop ball");
		return;
	}

	m_smokeOk = propOk && multiOk && runSmoke();
	if (m_smokeOk) {
		spdlog::info("example-stage --smoke ok");
	} else {
		spdlog::error("example-stage --smoke failed");
	}
	if (auto* win = m_engine->getWindow()) {
		glfwSetWindowShouldClose(win, GLFW_TRUE);
	}
}

void StageApp::updateOrbitNav() {
	if (m_smoke) {
		return;
	}
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr;
	if (!ecs || !win) {
		return;
	}

	entt::entity cam = entt::null;
	for (auto entity : ecs->view<rigkit::ecs::CCamera, rigkit::ecs::COrbitDrive>()) {
		if (ecs->getComponent<rigkit::ecs::CCamera>(entity).active) {
			cam = entity;
			break;
		}
	}
	if (cam == entt::null) {
		return;
	}

	auto* ui = m_engine->getUiManager();
	bool gizmoBusy = false;
#if STAGE_WITH_EDITOR
	if (ui) {
		gizmoBusy = rigkit::meshEdit::isOverOrUsing();
	}
#endif
	const bool uiBlocks = (ui && ui->wantCaptureMouse()) || gizmoBusy;
	const bool kbBlocks = ui && ui->wantCaptureKeyboard();

	double mx = 0.0;
	double my = 0.0;
	glfwGetCursorPos(win, &mx, &my);

	int winW = 0;
	int winH = 0;
	glfwGetWindowSize(win, &winW, &winH);
	float bedX = 0.f;
	float bedY = 0.f;
	float bedW = static_cast<float>(winW);
	float bedH = static_cast<float>(winH);
	if (ui && ui->dockPassthroughCentral()) {
		float cx = 0.f, cy = 0.f, cw = 0.f, ch = 0.f;
		if (ui->centralViewRect(cx, cy, cw, ch) && cw > 1.f && ch > 1.f) {
			bedX = cx;
			bedY = cy;
			bedW = cw;
			bedH = ch;
		}
	}

	const bool shift = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
					   glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
	const bool ctrl = glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
					  glfwGetKey(win, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
	const bool left = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
	const bool mid = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS;
	const bool panChord = shift || ctrl;
	const bool leftPress = left && !m_orbitWasLeft;
	const bool leftRelease = !left && m_orbitWasLeft;
	const bool midPress = mid && !m_orbitWasMid;
	m_orbitWasLeft = left;
	m_orbitWasMid = mid;

#if STAGE_WITH_EDITOR
	const float pickLocalX = static_cast<float>(mx) - bedX;
	const float pickLocalY = static_cast<float>(my) - bedY;
	const bool overBed =
		pickLocalX >= 0.f && pickLocalY >= 0.f && pickLocalX < bedW && pickLocalY < bedH;
	if (leftPress) {
		m_pickArmed = !uiBlocks && !panChord && overBed;
		m_pickDownX = static_cast<float>(mx);
		m_pickDownY = static_cast<float>(my);
	}
	if (m_pickArmed && left) {
		const float dx = static_cast<float>(mx) - m_pickDownX;
		const float dy = static_cast<float>(my) - m_pickDownY;
		if (dx * dx + dy * dy > 16.f) {
			m_pickArmed = false;
		}
	}
	if (leftRelease && m_pickArmed) {
		m_pickArmed = false;
		if (!uiBlocks && overBed && bedW > 1.f && bedH > 1.f) {
			rigkit::meshEdit::PickHit hit;
			if (rigkit::meshEdit::pickObject(*ecs, static_cast<int>(bedW), static_cast<int>(bedH),
											 pickLocalX, pickLocalY, hit)) {
				rigkit::selectEntityOnly(*ecs, hit.entity);
				if (ecs->hasComponent<rigkit::ecs::CFaceSelection>(hit.entity)) {
					ecs->getComponent<rigkit::ecs::CFaceSelection>(hit.entity).clear();
				}
				if (ecs->hasComponent<rigkit::ecs::CVertexSelection>(hit.entity)) {
					ecs->getComponent<rigkit::ecs::CVertexSelection>(hit.entity).clear();
				}
			} else {
				rigkit::selectEntityOnly(*ecs, entt::null);
			}
		}
	}
#else
	(void)leftRelease;
#endif

	const bool zoomInDown = ctrl && !kbBlocks &&
							(glfwGetKey(win, GLFW_KEY_EQUAL) == GLFW_PRESS ||
							 glfwGetKey(win, GLFW_KEY_KP_ADD) == GLFW_PRESS);
	const bool zoomOutDown = ctrl && !kbBlocks &&
							 (glfwGetKey(win, GLFW_KEY_MINUS) == GLFW_PRESS ||
							  glfwGetKey(win, GLFW_KEY_KP_SUBTRACT) == GLFW_PRESS);
	const bool zoomInPress = zoomInDown && !m_wasZoomIn;
	const bool zoomOutPress = zoomOutDown && !m_wasZoomOut;
	m_wasZoomIn = zoomInDown;
	m_wasZoomOut = zoomOutDown;

	rig::OrbitNavFrame frame;
	frame.mouseX = static_cast<float>(mx);
	frame.mouseY = static_cast<float>(my);
	frame.viewW = bedW;
	frame.viewH = bedH;
	frame.presentOrigin = rigkit::TextureYOrigin::BottomLeft;
	frame.wheel = uiBlocks ? 0.f : m_engine->getScrollDelta().y;
	if (!uiBlocks) {
		if (zoomInPress) {
			frame.wheel += 1.f;
		}
		if (zoomOutPress) {
			frame.wheel -= 1.f;
		}
	}
	frame.blocked = uiBlocks;
	frame.pan = !uiBlocks && (mid || (left && panChord));
	frame.orbit = !uiBlocks && left && !panChord;

	const float localX = frame.mouseX - bedX;
	const float localY = frame.mouseY - bedY;
	const bool panPress = !uiBlocks && (midPress || (leftPress && panChord));
	const bool orbitPress = !uiBlocks && leftPress && !panChord;
	if ((orbitPress || panPress) && bedW > 1.f && bedH > 1.f) {
		const float ndcX = 2.f * (localX / bedW) - 1.f;
		const float ndcY = rigkit::presentNdcYFromWidgetLocal(frame.presentOrigin, localY, bedH);
		const float aspect = bedW / bedH;
		frame.pivot = rig::orbitPickPivot(*ecs, cam, ndcX, ndcY, aspect);
		frame.havePivot = true;
		if (orbitPress) {
			m_orbitPivotPress = true;
		}
	} else if (std::fabs(frame.wheel) > 1e-4f && bedW > 1.f && bedH > 1.f) {
		const float ndcX = 2.f * (localX / bedW) - 1.f;
		const float ndcY = rigkit::presentNdcYFromWidgetLocal(frame.presentOrigin, localY, bedH);
		const float aspect = bedW / bedH;
		frame.pivot = rig::orbitPickPivot(*ecs, cam, ndcX, ndcY, aspect);
		frame.havePivot = true;
	} else if (frame.orbit) {
		frame.havePivot = m_orbitPivotPress;
		frame.pivot = m_orbitNav.pivot;
	}
	if (!frame.orbit && !frame.pan) {
		m_orbitPivotPress = false;
	}

	rig::orbitNavigate(*ecs, cam, frame, m_orbitNav);
}

void StageApp::updateInteractiveInput() {
	if (m_smoke || !m_openPath.empty()) {
		return;
	}
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr;
	if (!ecs || !win) {
		return;
	}
	auto* ui = m_engine->getUiManager();
	if (ui && ui->wantCaptureKeyboard()) {
		m_wasDropKey = false;
		return;
	}
	const bool dropDown = glfwGetKey(win, GLFW_KEY_SPACE) == GLFW_PRESS;
	const bool dropPress = dropDown && !m_wasDropKey;
	m_wasDropKey = dropDown;
	if (!dropPress) {
		return;
	}
	const float angle = static_cast<float>(m_dropCount++) * 1.1f;
	const glm::vec3 at{0.6f * std::cos(angle), 3.4f, 0.6f * std::sin(angle)};
	const glm::vec3 vel{-0.3f * std::sin(angle), 0.f, 0.3f * std::cos(angle)};
	stage::spawn(*ecs, "drop", at, vel);
}

void StageApp::update(float dt) {
	if (m_present) {
		if (++m_presentFrames >= 3) {
			m_presentOk = !rigkit::ecs::surfacePresentFailed();
			if (!m_presentOk) {
				spdlog::error("stage present: surface shader or asset failed");
			} else {
				spdlog::info("stage present: surface ok");
			}
			if (auto* win = m_engine->getWindow()) {
				glfwSetWindowShouldClose(win, GLFW_TRUE);
			}
		}
	}

	updateOrbitNav();
	updateInteractiveInput();

	if (m_smoke || !m_openPath.empty() || !m_python || !m_python->available()) {
		return;
	}
	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	std::string err;
	if (!stage::runScripts(*ecs, *m_python, dt, &err)) {
		if (err != m_scriptError) {
			m_scriptError = err;
			spdlog::error("Stage script: {}", err);
		}
		return;
	}
	m_scriptError.clear();
}
