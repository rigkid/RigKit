#pragma once

#include "core/U_core.h"

class LocationPhoneApp : public rigkit::IApp {
  public:
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float) override {}
	void draw() override {}

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

  private:
	bool runSmoke();

	bool m_smoke = false;
	bool m_smokeOk = false;
};
