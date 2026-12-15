#pragma once

#include "core/U_core.h"

#include <memory>
#include <string>

namespace rigkit {
class rigProject;
}

class LocationVrApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float dt) override;
	void draw() override {}

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

  private:
	void registerPacks();
	void tryLoadKitchenFixture();
	void runSmokeAndClose();

	bool m_smoke = false;
	bool m_smokeOk = false;
	bool m_loadRequested = false;
	std::shared_ptr<rigkit::rigProject> m_project;
};
