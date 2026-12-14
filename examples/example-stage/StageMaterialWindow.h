#pragma once

#if STAGE_WITH_EDITOR
#include "ImGuiPanel.h"

namespace stage {

/**
 * @brief Material preset browser and quick render-engine controls for example-stage.
 * @details Presets are plain `CRenderMaterial` POD values. Clicking a swatch assigns it
 * to the currently selected entity (or its child meshes when a group is selected).
 */
class StageMaterialWindow : public rigkit::ImGuiPanel {
  public:
	StageMaterialWindow();

  protected:
	void renderContents() override;

  private:
	int m_category = 0;
	bool m_keepMaps = false;
};

} // namespace stage
#endif
