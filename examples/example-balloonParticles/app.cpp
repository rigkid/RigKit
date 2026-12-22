#include "rendering/U_gladGlfw.h"
#include "app.h"

#include "core/IMui.h"
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "core/util/AppPaths.h"
#include "core/util/CommandLineArgs.h"
#include "ecs/MEcs.h"
#include "packs/rig3D/src/rig3D.h"
#include "packs/rigAudio/src/file/AudioFile.h"
#include "packs/rigAudio/src/rigAudio.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigImGui/src/Mui.h"
#include "packs/rigImGui/src/rigImGui.h"
#include "packs/rigProject/src/rigProject.h"
#include "packs/rigProjectComponent/src/rigProjectComponent.h"
#include "packs/rigRender3D/src/rigRender3D.h"
#include "packs/rigSimComponent/src/rigSimComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
#include "BalloonScene.h"
#include "CBalloon.h"
#include "CBalloonWorld.h"
#include "CMesh.h"
#include "COrbitDrive.h"
#include "CTransform.h"
#include "OrbitNav.h"

#include <imgui.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <spdlog/spdlog.h>

void BalloonApp::onUiAttached() {
	m_mui = rigkit::rigImGui::mui(m_engine);
}

void BalloonApp::parseCommandLineArgs(const rigkit::CommandLineArgs& args) {
	IApp::parseCommandLineArgs(args);
	if (args.hasFlag("smoke")) {
		m_smoke = true;
	}
}

void BalloonApp::attachChrome() {
	if (!m_mui) {
		return;
	}
	m_mui->setDockPassthroughCentral(true);
	m_mui->addAllHostPanels();
}

void BalloonApp::playPop(int serial) {
	if (!m_audio || !m_popWav || !m_popWav->loaded()) {
		return;
	}
	if (!m_audio->mixer().running() && !m_audio->mixer().start()) {
		spdlog::warn("balloon: mixer did not start ({})", m_audio->mixer().lastError());
		return;
	}
	const float pitch = 0.88f + 0.045f * static_cast<float>(serial % 7);
	const float gain = 0.58f + 0.04f * static_cast<float>((serial * 3) % 5);
	m_audio->mixer().play(m_popWav, gain, pitch);
}

entt::entity BalloonApp::spawnAt(const glm::vec3& at) {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs) {
		return entt::null;
	}
	const auto spawned = balloon::spawnBalloon(*ecs, at);
	if (spawned == entt::null || !ecs->hasComponent<balloon::CBalloon>(spawned)) {
		return entt::null;
	}
	playPop(ecs->getComponent<balloon::CBalloon>(spawned).serial);
	return spawned;
}

void BalloonApp::bedRect(float& x, float& y, float& w, float& h) const {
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

bool BalloonApp::runSmoke() {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	if (!ecs) {
		spdlog::error("balloon smoke: no ECS");
		return false;
	}
	const char* names[] = {"balloon-world", "balloon-floor", "balloon-camera", "balloon-light"};
	const auto camera = balloon::cameraEntity(*ecs);
	if (camera == entt::null || !ecs->hasComponent<rigkit::ecs::COrbitDrive>(camera)) {
		spdlog::error("balloon smoke: orbit camera missing");
		return false;
	}
	const auto world = balloon::worldEntity(*ecs);
	if (world == entt::null || !ecs->hasComponent<balloon::CBalloonWorld>(world) ||
		!(ecs->getComponent<balloon::CBalloonWorld>(world).spawnRate > 0.f)) {
		spdlog::error("balloon smoke: spawn rate missing");
		return false;
	}
	for (const char* name : names) {
		if (balloon::find(*ecs, name) == entt::null) {
			spdlog::error("balloon smoke: missing {}", name);
			return false;
		}
	}
	const auto spawned = balloon::spawnBalloon(*ecs, {0.f, 1.2f, 0.f});
	if (spawned == entt::null || !ecs->hasComponent<balloon::CBalloon>(spawned)) {
		spdlog::error("balloon smoke: spawn failed");
		return false;
	}
	auto& balloon = ecs->getComponent<balloon::CBalloon>(spawned);
	if (balloon.rope == entt::null || !ecs->hasComponent<rigkit::ecs::CMesh>(balloon.rope)) {
		spdlog::error("balloon smoke: rope missing");
		return false;
	}
	const auto ropeBefore = ecs->getComponent<rigkit::ecs::CMesh>(balloon.rope).positions;
	const float y0 = ecs->getComponent<rigkit::ecs::CTransform>(spawned).position.y;
	for (int i = 0; i < 45; ++i) {
		balloon::stepBalloons(*ecs, 1.f / 60.f);
	}
	if (!ecs->hasComponent<balloon::CBalloon>(spawned)) {
		spdlog::error("balloon smoke: balloon despawned too soon");
		return false;
	}
	const float y1 = ecs->getComponent<rigkit::ecs::CTransform>(spawned).position.y;
	if (!(y1 > y0 + 0.04f)) {
		spdlog::error("balloon smoke: balloon did not float ({:.3f} -> {:.3f})", y0, y1);
		return false;
	}
	const auto& ropeAfter = ecs->getComponent<rigkit::ecs::CMesh>(balloon.rope).positions;
	if (ropeAfter.size() != ropeBefore.size() || ropeAfter.size() < 4) {
		spdlog::error("balloon smoke: rope points {}", ropeAfter.size());
		return false;
	}
	const glm::vec3 tipDelta = ropeAfter.back() - ropeBefore.back();
	if (glm::length(tipDelta) < 0.01f) {
		spdlog::error("balloon smoke: rope tip did not move");
		return false;
	}
	const std::string wav =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "audio/balloon.wav");
	if (!m_popWav || !m_popWav->load(wav)) {
		spdlog::error("balloon smoke: balloon.wav missing at {}", wav);
		return false;
	}
	spdlog::info("example-balloonParticles --smoke ok");
	return true;
}

void BalloonApp::setup() {
	spdlog::info(m_smoke ? "Balloon smoke" : "Balloon particles");
	m_engine->setClearColor(0.015f, 0.018f, 0.04f, 1.f);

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
	packs->registerPack<rigkit::rigSimComponent>();
	m_audio = std::make_shared<rigkit::rigAudio>();
	packs->registerPack(m_audio);
	if (!m_smoke) {
		packs->registerPack<rigkit::rigImGui>();
	}
	packs->initAll();
	packs->setupAll();

	if (!m_smoke) {
		m_mui = rigkit::rigImGui::mui(m_engine);
		attachChrome();
		if (m_mui) {
			m_mui->addViewportOverlay(
				[this](float x, float y, float w, float h) { drawCrosshair(x, y, w, h); });
		}
	}

	auto* ecs = m_engine->getECSManager();
	if (!ecs) {
		return;
	}
	balloon::registerComponents(*ecs);
	balloon::buildScene(*ecs);

	m_popWav = std::make_shared<rigkit::audio::AudioFile>();
	const std::string wav =
		rigkit::appPaths::joinPath(rigkit::appPaths::getDataDir(), "audio/balloon.wav");
	if (!m_popWav->load(wav)) {
		spdlog::warn("balloon: could not load {}", wav);
	}
	if (m_audio && !m_smoke) {
		if (!m_audio->mixer().start()) {
			spdlog::warn("balloon: mixer did not start ({})", m_audio->mixer().lastError());
		}
	}

	if (!m_smoke) {
		spdlog::info("Balloon controls: LMB drag orbit  Shift/Middle pan  wheel zoom  "
					 "hold LMB still to spawn at Spawn Rate  soft pop per balloon");
		return;
	}

	m_smokeOk = runSmoke();
	if (!m_smokeOk) {
		spdlog::error("example-balloonParticles --smoke failed");
	}
}

void BalloonApp::updateOrbit() {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr;
	if (!ecs || !win) {
		return;
	}

	const auto cam = balloon::cameraEntity(*ecs);
	if (cam == entt::null || !ecs->hasComponent<rigkit::ecs::COrbitDrive>(cam)) {
		return;
	}

	auto* ui = m_engine->getUiManager();
	const bool uiBlocks = ui && ui->wantCaptureMouse();
	const bool kbBlocks = ui && ui->wantCaptureKeyboard();

	double mx = 0.0;
	double my = 0.0;
	glfwGetCursorPos(win, &mx, &my);
	float bedX = 0.f, bedY = 0.f, bedW = 1.f, bedH = 1.f;
	bedRect(bedX, bedY, bedW, bedH);
	const float localX = static_cast<float>(mx) - bedX;
	const float localY = static_cast<float>(my) - bedY;
	const bool overBed = localX >= 0.f && localY >= 0.f && localX < bedW && localY < bedH;

	const bool shift = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
					   glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
	const bool ctrl = glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
					  glfwGetKey(win, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
	const bool left = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
	const bool mid = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_MIDDLE) == GLFW_PRESS;
	const bool panChord = shift || ctrl;
	const bool leftPress = left && !m_orbitWasLeft;
	const bool midPress = mid && !m_orbitWasMid;
	m_orbitWasLeft = left;
	m_orbitWasMid = mid;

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

void BalloonApp::updatePlay(float dt) {
	auto* ecs = m_engine ? m_engine->getECSManager() : nullptr;
	GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr;
	if (!ecs || !win) {
		return;
	}

	auto* ui = m_engine->getUiManager();
	const bool uiMouse = ui && ui->wantCaptureMouse();

	double mx = 0.0;
	double my = 0.0;
	glfwGetCursorPos(win, &mx, &my);
	float bedX = 0.f, bedY = 0.f, bedW = 1.f, bedH = 1.f;
	bedRect(bedX, bedY, bedW, bedH);
	const float localX = static_cast<float>(mx) - bedX;
	const float localY = static_cast<float>(my) - bedY;
	const bool overBed = localX >= 0.f && localY >= 0.f && localX < bedW && localY < bedH;

	const auto world = balloon::worldEntity(*ecs);
	float planeY = 1.15f;
	float lift = 0.42f;
	float spawnRate = 8.f;
	if (world != entt::null && ecs->hasComponent<balloon::CBalloonWorld>(world)) {
		const auto& scene = ecs->getComponent<balloon::CBalloonWorld>(world);
		planeY = scene.mousePlaneY;
		lift = scene.spawnLift;
		spawnRate = scene.spawnRate;
	}

	glm::vec3 mouseAt{0.f, planeY, 0.f};
	bool haveMouse = false;
	if (overBed && !uiMouse && bedW > 1.f && bedH > 1.f) {
		glm::vec3 orig, dir;
		if (balloon::viewportRay(*ecs, static_cast<int>(bedW), static_cast<int>(bedH), localX,
								 localY, orig, dir) &&
			balloon::planeHit(orig, dir, planeY, mouseAt)) {
			haveMouse = true;
		}
	}

	const bool shift = glfwGetKey(win, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
					   glfwGetKey(win, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;
	const bool ctrl = glfwGetKey(win, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
					  glfwGetKey(win, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
	const bool panChord = shift || ctrl;
	const bool left = glfwGetMouseButton(win, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
	const bool leftPress = left && !m_leftWas;
	m_leftWas = left;
	if (leftPress && overBed && !uiMouse && !panChord) {
		m_spawnArmed = true;
		m_spawnHold = 0.f;
		m_spawnDownX = static_cast<float>(mx);
		m_spawnDownY = static_cast<float>(my);
		m_spawning = false;
		m_spawnAccum = 0.f;
	}
	if (m_spawnArmed && left) {
		const float dx = static_cast<float>(mx) - m_spawnDownX;
		const float dy = static_cast<float>(my) - m_spawnDownY;
		if (dx * dx + dy * dy > 16.f) {
			m_spawnArmed = false;
			m_spawning = false;
			m_spawnAccum = 0.f;
			m_spawnHold = 0.f;
		} else {
			m_spawnHold += dt;
			if (haveMouse && m_spawnHold >= 0.12f) {
				if (!m_spawning) {
					m_spawning = true;
					spawnAt(mouseAt + glm::vec3{0.f, lift, 0.f});
					m_spawnAccum = 0.f;
				}
				const float interval = 1.f / std::max(spawnRate, 0.25f);
				m_spawnAccum += dt;
				while (m_spawnAccum >= interval) {
					spawnAt(mouseAt + glm::vec3{0.f, lift, 0.f});
					m_spawnAccum -= interval;
				}
			}
		}
	}
	if (!left) {
		if (m_spawnArmed && !m_spawning && haveMouse) {
			spawnAt(mouseAt + glm::vec3{0.f, lift, 0.f});
		}
		m_spawnArmed = false;
		m_spawning = false;
		m_spawnHold = 0.f;
		m_spawnAccum = 0.f;
	}

	balloon::stepBalloons(*ecs, dt);
}

void BalloonApp::update(float dt) {
	if (m_smoke) {
		return;
	}
	// imgui.ini RigVisibility can hide host panels after setup. Show Scene and
	// Properties on the second frame, after that restore.
	++m_frames;
	if (!m_hostChromeShown && m_frames >= 2 && m_mui) {
		m_mui->setWindowVisibility("Scene", true);
		m_mui->setWindowVisibility("Properties", true);
		m_hostChromeShown = true;
	}
	updateOrbit();
	updatePlay(dt);
}

void BalloonApp::drawCrosshair(float bedX, float bedY, float bedW, float bedH) {
	GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr;
	if (!win || bedW <= 1.f || bedH <= 1.f) {
		return;
	}

	const ImVec2 mouse = ImGui::GetIO().MousePos;
	const bool overBed =
		mouse.x >= bedX && mouse.y >= bedY && mouse.x < bedX + bedW && mouse.y < bedY + bedH;
	const bool uiMouse = ImGui::GetIO().WantCaptureMouse;
	const bool show = overBed && !uiMouse;
	if (show) {
		// ImGui hides the OS cursor when the requested shape is None, so the
		// crosshair is the pointer and its center stays on the hotspot.
		ImGui::SetMouseCursor(ImGuiMouseCursor_None);
		glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_HIDDEN);
		m_cursorHidden = true;

		ImDrawList* draw = ImGui::GetForegroundDrawList();
		const float gap = 3.f;
		const float arm = 10.f;
		const ImU32 edge = IM_COL32(12, 10, 6, 220);
		const ImU32 ink = IM_COL32(255, 214, 64, 255);
		const ImVec2 arms[4][2] = {
			{{mouse.x - arm, mouse.y}, {mouse.x - gap, mouse.y}},
			{{mouse.x + gap, mouse.y}, {mouse.x + arm, mouse.y}},
			{{mouse.x, mouse.y - arm}, {mouse.x, mouse.y - gap}},
			{{mouse.x, mouse.y + gap}, {mouse.x, mouse.y + arm}},
		};
		for (const auto& armLine : arms) {
			draw->AddLine(armLine[0], armLine[1], edge, 3.f);
			draw->AddLine(armLine[0], armLine[1], ink, 1.4f);
		}
		return;
	}
	if (m_cursorHidden) {
		if (ImGui::GetMouseCursor() == ImGuiMouseCursor_None) {
			ImGui::SetMouseCursor(ImGuiMouseCursor_Arrow);
		}
		glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
		m_cursorHidden = false;
	}
}

void BalloonApp::exit() {
	if (GLFWwindow* win = m_engine ? m_engine->getWindow() : nullptr) {
		glfwSetInputMode(win, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
	}
	if (m_audio) {
		m_audio->mixer().stop();
	}
}
