#pragma once

#include "core/U_core.h"

#include <string>

class PackTreeApp : public rigkit::IApp {
  public:
	PackTreeApp();
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float) override {}
	void draw() override {}

  private:
	bool m_smoke = false;
	bool m_allEdges = false;
	bool m_showOptional = true;
	std::string m_packsDir;
	std::string m_outDir;
};
