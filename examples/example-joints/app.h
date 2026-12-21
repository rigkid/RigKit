#pragma once

#include <string>

#include "core/U_core.h"
#include "packs/rigProject/src/Rigz.h"
#include "OrbitNav.h"

namespace rigkit {
class Mui;
} // namespace rigkit

/**
 * @brief Open a Rig document with `rig.sim.joint` entities and drag the axes.
 * @details `--rig=<file>` opens a `.rig` / `.rigz` (default: `data/gantry.rig`). Joints are
 * ordinary entities; select one in the hierarchy and drag `Position` in Properties. Mouse:
 * drag orbits, Shift or middle drag pans, wheel dollies. `--smoke` runs headless checks.
 */
class JointsApp : public rigkit::IApp {
  public:
	~JointsApp() override;
	void parseCommandLineArgs(const rigkit::CommandLineArgs& args) override;
	void setup() override;
	void update(float dt) override;
	void draw() override {}

	bool smokeFailed() const { return m_smoke && !m_smokeOk; }

  private:
	bool openDocument(const std::string& path);
	bool runSmoke();
	bool runKinematicSmoke();
	bool runJoltSmoke();
	void updateOrbitNav();

	bool m_smoke = false;
	bool m_smokeOk = false;
	std::string m_rigPath;
	rig::OrbitNavState m_orbitNav;
	rigkit::project::PackageOpen m_package;
};
