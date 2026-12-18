#include "PartyModelsWindow.h"

#include "core/RigKitEngine.h"
#include "ecs/MEcs.h"
#include "CPartySpawn.h"
#include "Mui.h"
#include "PartyScene.h"
#include "rigImGui.h"

#include <imgui.h>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <string>
#include <vector>

namespace party {

PartyModelsWindow::PartyModelsWindow() : rigkit::ImGuiPanel("Models") {
	setCategory("App");
}

void PartyModelsWindow::renderContents() {
	auto* engine = getEngine();
	auto* ecs = engine ? engine->getECSManager() : nullptr;
	if (!ecs) {
		ImGui::TextDisabled("No scene");
		return;
	}

	const glm::vec3 at = cursorPosition(*ecs);
	ImGui::Text("Spawn at 3D cursor  %.2f  %.2f  %.2f", at.x, at.y, at.z);
	ImGui::Separator();

	if (ImGui::Button("Present (red)")) {
		spawnPresent(*ecs, at, 0.78f, 0.12f, 0.16f, nextSpawnName(*ecs, "present"));
	}
	if (ImGui::Button("Present (green)")) {
		spawnPresent(*ecs, at, 0.12f, 0.48f, 0.22f, nextSpawnName(*ecs, "present"));
	}
	if (ImGui::Button("Present (blue)")) {
		spawnPresent(*ecs, at, 0.18f, 0.28f, 0.72f, nextSpawnName(*ecs, "present"));
	}
	if (ImGui::Button("Party popper")) {
		spawnPopper(*ecs, at, nextSpawnName(*ecs, "popper"));
	}
	if (ImGui::Button("Walker")) {
		const auto pad = nextFreePad(*ecs);
		spawnWalker(*ecs, at, nextSpawnName(*ecs, "walker"), pad);
	}
	ImGui::TextDisabled("Walker 2 uses IJKL, U/O turn, Right Shift sprint");

	ImGui::Separator();
	if (ImGui::Button("Load model...")) {
		if (auto* mui = rigkit::rigImGui::mui(engine)) {
			mui->openFileDialog("Load model",
								{".obj", ".gltf", ".glb", ".fbx", ".stl", ".ply", ".dae"},
								[engine](const std::string& path) {
									auto* live = engine ? engine->getECSManager() : nullptr;
									if (!live || path.empty()) {
										return;
									}
									std::string error;
									const auto name = nextSpawnName(*live, "model");
									if (spawnLoaded(*live, path, cursorPosition(*live), name,
													&error) == entt::null) {
										spdlog::error("party: load {} failed: {}", path, error);
									}
								});
		}
	}
	ImGui::TextDisabled("OBJ, glTF, FBX, STL, PLY, DAE");

	ImGui::Separator();
	ImGui::TextUnformatted("Spawned");
	const auto spawned = spawnedModels(*ecs);
	if (spawned.empty()) {
		ImGui::TextDisabled("None yet");
		return;
	}
	for (auto entity : spawned) {
		const std::string name = ecs->entityName(entity);
		const auto& spawn = ecs->getComponent<CPartySpawn>(entity);
		ImGui::BulletText("%s  %s", name.c_str(), spawn.kind.c_str());
		if (!spawn.path.empty()) {
			ImGui::SameLine();
			ImGui::TextDisabled("%s",
								std::filesystem::path(spawn.path).filename().string().c_str());
		}
	}
}

} // namespace party
