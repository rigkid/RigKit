#include "rendering/U_gladGlfw.h"
#include "app.h"

#include "core/IMui.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "packs/rig3D/src/rig3D.h"
#include "packs/rigAssimp/src/rigAssimp.h"
#include "packs/rigAudio/src/file/AudioFile.h"
#include "packs/rigAudio/src/rigAudio.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigImGui/src/MWindow.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigMeshEdit/src/MeshGizmo.h"
#include "packs/rigMeshEdit/src/MeshPick.h"
#include "packs/rigMeshEdit/src/rigMeshEdit.h"
#include "packs/rigObj/src/rigObj.h"
#include "packs/rigParticles/src/rigParticles.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigProjectComponent/src/rigProjectComponent.h"
#include "packs/rigRender3D/src/rigRender3D.h"
#include "packs/rigSimComponent/src/rigSimComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "CPartyPopper.h"
#include "CPartyWalker.h"
#include "CTransform.h"
#include "EntityPick.h"
#include "PartyModelsWindow.h"
#include "PartyScene.h"
#include "SParticlesUpdate.h"

#include <imgui.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <imgui_internal.h>
#include <spdlog/spdlog.h>

void PartyApp::onUiAttached() {
	m_mui = rigkit::rigImGui::mui(m_engine);
}

void PartyApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

void PartyApp::attachChrome() {
	if (!m_mui) {
		return;
	}
	m_mui->setDockPassthroughCentral(true);
	if (auto* wm = m_mui->getWindowManager()) {
		wm->createWindow<party::PartyModelsWindow>();
		wm->showWindow("Models");
	}
	m_mui->setDockLayoutBuilder([this](ImGuiID dockspaceId) {
		ImGuiDockNode* node = ImGui::DockBuilderGetNode(dockspaceId);
		if (!node || node->IsSplitNode()) {
			m_mui->setDockLayoutBuilder(nullptr);
			return;
		}
		const ImGuiViewport* vp = ImGui::GetMainViewport();
		ImGui::DockBuilderRemoveNode(dockspaceId);
		ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(dockspaceId, vp->WorkSize);
		ImGuiID right = 0, center = 0;
		ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Right, 0.28f, &right, &center);
		ImGui::DockBuilderDockWindow("Models", right);
		ImGui::DockBuilderDockWindow("Mesh Edit", right);
		ImGui::DockBuilderDockWindow("Properties", right);
		ImGui::DockBuilderFinish(dockspaceId);
		m_mui->setDockLayoutBuilder(nullptr);
	});
}

void PartyApp::playPop() {
	if (!m_audio || !m_popWav || !m_popWav->loaded()) {
		return;
	}
	if (!m_audio->mixer().running() && !m_audio->mixer().start()) {
		spdlog::warn("party: mixer did not start ({})", m_audio->mixer().lastError());
		return;
	}
	m_audio->mixer().play(m_popWav, 0.9f);
}

void PartyApp::bedRect(float& x, float& y, float& w, float& h) const {
	x = 0.f;
	y = 0.f;
	w = 1.f;
	h = 1.f;
	if (!m_engine) {
		return;
	}
	w = static_cast<float>(m_engine->getWindowWidth());
	h = static_cast<float>(m_engine->getWindowHeight());
	if (auto* ui = m_engine->getUiManager()) {
		if (ui->dockPassthroughCentral()) {
			float cx = 0.f, cy = 0.f, cw = 0.f, ch = 0.f;
			if (ui->centralViewRect(cx, cy, cw, ch) && cw > 1.f && ch > 1.f) {
				x = cx;
				y = cy;
				w = cw;
				h = ch;
			}
		}
	}
}

bool PartyApp::runSmoke() {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs) {
		spdlog::error("party smoke: no ECS");
		return false;
	}
	const char* names[] = {"walker",	  "party-camera",  "party-cursor",	   "party-floor",
						   "present-red", "present-green", "present-blue",	   "popper-a",
						   "popper-b",	  "popper-a-wire", "popper-a-confetti"};
	for (const char* name : names) {
		if (party::find(*ecs, name) == entt::null) {
			spdlog::error("party smoke: missing {}", name);
			return false;
		}
	}
	const auto popper = party::find(*ecs, "popper-a");
	if (!ecs->hasComponent<party::CPartyPopper>(popper)) {
		spdlog::error("party smoke: popper-a has no CPartyPopper");
		return false;
	}
	if (!party::popPopper(*ecs, popper)) {
		spdlog::error("party smoke: popper-a did not pop");
		return false;
	}
	party::setCursorPosition(*ecs, {0.4f, 0.02f, 0.4f});
	const auto spawned =
		party::spawnPresent(*ecs, party::cursorPosition(*ecs), 0.7f, 0.2f, 0.5f, "present-smoke");
	if (spawned == entt::null || party::find(*ecs, "present-smoke") == entt::null) {
		spdlog::error("party smoke: spawn present failed");
		return false;
	}
	const auto second = party::spawnWalker(*ecs, party::cursorPosition(*ecs), "walker-smoke",
										   party::CPartyWalker::Pad::Secondary);
	if (second == entt::null || party::find(*ecs, "walker-smoke") == entt::null ||
		!ecs->hasComponent<party::CPartyWalker>(second) ||
		ecs->getComponent<party::CPartyWalker>(second).pad != party::CPartyWalker::Pad::Secondary) {
		spdlog::error("party smoke: spawn second walker failed");
		return false;
	}
	std::string wav =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "audio/popper.wav");
	if (!m_popWav || !m_popWav->load(wav)) {
		spdlog::error("party smoke: popper.wav missing at {}", wav);
		return false;
	}
	spdlog::info("example-party --smoke ok");
	return true;
}

void PartyApp::setup() {
	spdlog::info(m_smoke ? "Party smoke" : "Party");
	m_engine->setClearColor(0.f, 0.f, 0.f, 1.f);

	auto* packs = m_engine->getPackManager();
	if (!packs) {
		return;
	}
	packs->registerPack<rigkit::rigComponent>();
	packs->registerPack<rigkit::rigProjectComponent>();
	packs->registerPack<rigkit::rigProject>();
	packs->registerPack<rigkit::rigSystems>();
	packs->registerPack<rigkit::rig3D>();
	packs->registerPack<rigkit::rigRender3D>();
	packs->registerPack<rigkit::rigObj>();
	packs->registerPack<rigkit::rigAssimp>();
	packs->registerPack<rigkit::rigSimComponent>();
	packs->registerPack<rigkit::rigParticles>();
	m_audio = std::make_shared<rigkit::rigAudio>();
	packs->registerPack(m_audio);
	if (!m_smoke) {
		packs->registerPack<rigkit::rigImGui>();
		packs->registerPack<rigkit::rigMeshEdit>();
	}
	packs->initAll();
	packs->setupAll();

	if (!m_smoke) {
		m_mui = rigkit::rigImGui::mui(m_engine);
		attachChrome();
	}

	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	party::registerComponents(*ecs);
	party::buildScene(*ecs);

	m_popWav = std::make_shared<rigkit::audio::AudioFile>();
	const std::string wav =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "audio/popper.wav");
	if (!m_popWav->load(wav)) {
		spdlog::warn("party: could not load {}", wav);
	}
	if (m_audio && !m_smoke) {
		if (!m_audio->mixer().start()) {
			spdlog::warn("party: mixer did not start ({})", m_audio->mixer().lastError());
		}
	}

	if (!m_smoke) {
		spdlog::info("Party controls: P1 WASD or arrows, Left Shift sprint, RMB look  "
					 "P2 IJKL, U/O turn, Right Shift sprint  "
					 "LMB drag a popper wire  click places the 3D cursor  "
					 "Windows > Models spawns walkers, presents, and mesh files");
		return;
	}

	m_smokeOk = runSmoke();
	if (!m_smokeOk) {
		spdlog::error("example-party --smoke failed");
	}
}

void PartyApp::updatePlay(float dt) {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr;
	if (!ecs || !win) {
		return;
	}

	auto* ui = m_engine->getUiManager();
	const bool uiMouse = ui && ui->wantCaptureMouse();
	const bool uiKeys = ui && ui->wantCaptureKeyboard();
	const bool gizmoBusy = rigkit::meshEdit::isOverOrUsing();

	double mx = 0.0;
	double my = 0.0;
	glfwGetCursorPos(win, &mx, &my);
	float bedX = 0.f, bedY = 0.f, bedW = 1.f, bedH = 1.f;
	bedRect(bedX, bedY, bedW, bedH);
	const float localX = static_cast<float>(mx) - bedX;
	const float localY = static_cast<float>(my) - bedY;
	const bool overBed = localX >= 0.f && localY >= 0.f && localX < bedW && localY < bedH;

	const auto lead = party::cameraLeadWalker(*ecs);
	if (lead != entt::null && ecs->hasComponent<party::CPartyWalker>(lead)) {
		auto& look = ecs->getComponent<party::CPartyWalker>(lead);
		const bool rmb = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
		if (rmb && overBed && !uiMouse) {
			if (!m_looking) {
				m_looking = true;
				m_lastMouseX = static_cast<float>(mx);
				m_lastMouseY = static_cast<float>(my);
				glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
			}
			const float dx = static_cast<float>(mx) - m_lastMouseX;
			const float dy = static_cast<float>(my) - m_lastMouseY;
			look.yaw -= dx * look.lookSensitivity;
			look.pitch = std::clamp(look.pitch + dy * look.lookSensitivity, -1.15f, 1.15f);
			m_lastMouseX = static_cast<float>(mx);
			m_lastMouseY = static_cast<float>(my);
		} else if (m_looking) {
			m_looking = false;
			glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		}
	}

	if (!uiKeys) {
		for (auto walker : party::walkers(*ecs)) {
			if (!ecs->hasComponent<rigkit::ecs::CTransform>(walker)) {
				continue;
			}
			auto& walk = ecs->getComponent<party::CPartyWalker>(walker);
			glm::vec3 move{0.f};
			bool sprint = false;
			if (walk.pad == party::CPartyWalker::Pad::Primary) {
				if (glfwGetKey(win, GLFW_KEY_W) == GLFW_PRESS ||
					glfwGetKey(win, GLFW_KEY_UP) == GLFW_PRESS) {
					move.z -= 1.f;
				}
				if (glfwGetKey(win, GLFW_KEY_S) == GLFW_PRESS ||
					glfwGetKey(win, GLFW_KEY_DOWN) == GLFW_PRESS) {
					move.z += 1.f;
				}
				if (glfwGetKey(win, GLFW_KEY_A) == GLFW_PRESS ||
					glfwGetKey(win, GLFW_KEY_LEFT) == GLFW_PRESS) {
					move.x -= 1.f;
				}
				if (glfwGetKey(win, GLFW_KEY_D) == GLFW_PRESS ||
					glfwGetKey(win, GLFW_KEY_RIGHT) == GLFW_PRESS) {
					move.x += 1.f;
				}
				sprint = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS;
			} else {
				if (glfwGetKey(win, GLFW_KEY_I) == GLFW_PRESS) {
					move.z -= 1.f;
				}
				if (glfwGetKey(win, GLFW_KEY_K) == GLFW_PRESS) {
					move.z += 1.f;
				}
				if (glfwGetKey(win, GLFW_KEY_J) == GLFW_PRESS) {
					move.x -= 1.f;
				}
				if (glfwGetKey(win, GLFW_KEY_L) == GLFW_PRESS) {
					move.x += 1.f;
				}
				if (glfwGetKey(win, GLFW_KEY_U) == GLFW_PRESS) {
					walk.yaw += 2.2f * dt;
				}
				if (glfwGetKey(win, GLFW_KEY_O) == GLFW_PRESS) {
					walk.yaw -= 2.2f * dt;
				}
				sprint = glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
			}
			if (glm::length(move) > 0.f) {
				move = glm::normalize(move);
				const float cy = std::cos(walk.yaw);
				const float sy = std::sin(walk.yaw);
				const glm::vec3 world{move.x * cy + move.z * sy, 0.f, -move.x * sy + move.z * cy};
				const float speed = walk.speed * (sprint ? walk.sprint : 1.f);
				ecs->getComponent<rigkit::ecs::CTransform>(walker).position += world * speed * dt;
			}
		}
	}
	party::applyWalkerPose(*ecs);
	party::followCamera(*ecs);

	const bool left = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
	const bool leftPress = left && !m_leftWas;
	const bool leftRelease = !left && m_leftWas;
	m_leftWas = left;

	if (m_pullPopper != entt::null && left &&
		ecs->hasComponent<party::CPartyPopper>(m_pullPopper)) {
		auto& pop = ecs->getComponent<party::CPartyPopper>(m_pullPopper);
		if (!pop.popped) {
			const float dy = static_cast<float>(my) - m_pullStartY;
			pop.pull = std::clamp(dy / 90.f, 0.f, 1.f);
			party::stretchPopperWire(*ecs, m_pullPopper);
			if (pop.pull >= pop.pullThreshold && party::popPopper(*ecs, m_pullPopper)) {
				playPop();
			}
		}
	}

	if (leftPress) {
		m_pickArmed = !uiMouse && !gizmoBusy && overBed;
		m_pickDownX = static_cast<float>(mx);
		m_pickDownY = static_cast<float>(my);
		if (m_pickArmed && bedW > 1.f && bedH > 1.f) {
			rigkit::meshEdit::PickHit hit;
			if (rigkit::meshEdit::pickObject(*ecs, static_cast<int>(bedW), static_cast<int>(bedH),
											 localX, localY, hit)) {
				const auto popper = party::popperFromHit(*ecs, hit.entity);
				if (popper != entt::null) {
					m_pullPopper = popper;
					m_pullStartY = static_cast<float>(my);
					m_pickArmed = false;
					rigkit::selectEntityOnly(*ecs, popper);
				}
			}
		}
	}
	if (m_pickArmed && left) {
		const float dx = static_cast<float>(mx) - m_pickDownX;
		const float dy = static_cast<float>(my) - m_pickDownY;
		if (dx * dx + dy * dy > 16.f) {
			m_pickArmed = false;
		}
	}
	if (leftRelease) {
		if (m_pickArmed && !uiMouse && overBed && bedW > 1.f && bedH > 1.f) {
			rigkit::meshEdit::PickHit hit;
			glm::vec3 point = party::cursorPosition(*ecs);
			bool placed = false;
			if (rigkit::meshEdit::pickFace(*ecs, static_cast<int>(bedW), static_cast<int>(bedH),
										   localX, localY, hit)) {
				glm::vec3 orig, dir;
				if (party::viewportRay(*ecs, static_cast<int>(bedW), static_cast<int>(bedH), localX,
									   localY, orig, dir)) {
					point = orig + dir * hit.t;
					placed = true;
				}
				rigkit::selectEntityOnly(*ecs, hit.entity);
			} else {
				glm::vec3 orig, dir;
				if (party::viewportRay(*ecs, static_cast<int>(bedW), static_cast<int>(bedH), localX,
									   localY, orig, dir) &&
					party::groundHit(orig, dir, point)) {
					placed = true;
				}
				rigkit::selectEntityOnly(*ecs, entt::null);
			}
			if (placed) {
				party::setCursorPosition(*ecs, point);
			}
		}
		if (m_pullPopper != entt::null && ecs->hasComponent<party::CPartyPopper>(m_pullPopper)) {
			auto& pop = ecs->getComponent<party::CPartyPopper>(m_pullPopper);
			if (!pop.popped) {
				pop.pull = 0.f;
				party::stretchPopperWire(*ecs, m_pullPopper);
			}
		}
		m_pullPopper = entt::null;
		m_pickArmed = false;
	}

	party::syncCursorMesh(*ecs);
}

void PartyApp::update(float dt) {
	if (m_smoke) {
		return;
	}
	updatePlay(dt);
}

void PartyApp::exit() {
	if (GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr) {
		glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
	}
	if (m_audio) {
		m_audio->mixer().stop();
	}
}
