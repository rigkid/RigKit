#pragma once

#include <memory>

#include "core/U_core.h"
#include "OrbitNav.h"

namespace rigkit {
class Mui;
class rigAudio;
namespace audio {
class AudioFile;
}
} // namespace rigkit

class BalloonApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float dt) override;
	void draw() override {}
	void onUiAttached() override;
	void exit() override;

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

  private:
	bool runSmoke();
	void attachChrome();
	void updateOrbit();
	void updatePlay(float dt);
	void bedRect(float& x, float& y, float& w, float& h) const;
	void playPop(int serial);
	entt::entity spawnAt(const glm::vec3& at);
	void drawCrosshair(float bedX, float bedY, float bedW, float bedH);

	rigkit::Mui* m_mui = nullptr;
	std::shared_ptr<rigkit::rigAudio> m_audio;
	std::shared_ptr<rigkit::audio::AudioFile> m_popWav;
	bool m_smoke = false;
	bool m_smokeOk = false;
	bool m_hostChromeShown = false;
	int m_frames = 0;
	bool m_leftWas = false;
	bool m_spawning = false;
	bool m_spawnArmed = false;
	float m_spawnHold = 0.f;
	float m_spawnDownX = 0.f;
	float m_spawnDownY = 0.f;
	float m_spawnAccum = 0.f;
	bool m_orbitWasLeft = false;
	bool m_orbitWasMid = false;
	bool m_orbitPivotPress = false;
	bool m_wasZoomIn = false;
	bool m_wasZoomOut = false;
	rig::OrbitNavState m_orbitNav;
	bool m_cursorHidden = false;
};
