#pragma once

#include <entt/entt.hpp>
#include <memory>
#include <string>

#include "core/U_core.h"

namespace rigkit {
class Mui;
class rigAudio;
namespace audio {
class AudioFile;
}
} // namespace rigkit

class PartyApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float dt) override;
	void draw() override {}
	void onUiAttached() override;
	void exit() override;

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

	void playPop();

  private:
	bool runSmoke();
	void attachChrome();
	void updatePlay(float dt);
	void bedRect(float& x, float& y, float& w, float& h) const;

	rigkit::Mui* m_mui = nullptr;
	std::shared_ptr<rigkit::rigAudio> m_audio;
	std::shared_ptr<rigkit::audio::AudioFile> m_popWav;
	bool m_smoke = false;
	bool m_smokeOk = false;
	bool m_looking = false;
	bool m_leftWas = false;
	bool m_pickArmed = false;
	float m_pickDownX = 0.f;
	float m_pickDownY = 0.f;
	float m_lastMouseX = 0.f;
	float m_lastMouseY = 0.f;
	float m_pullStartY = 0.f;
	entt::entity m_pullPopper = entt::null;
};
