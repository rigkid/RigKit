#pragma once

#include "ImGuiPanel.h"

namespace party {

/**
 * @brief Spawn built-in presents / poppers or load a mesh file onto the 3D cursor.
 * @details Listed as Windows > Models. Host and pack windows stay registered.
 */
class PartyModelsWindow : public rigkit::ImGuiPanel {
  public:
	PartyModelsWindow();

  protected:
	void renderContents() override;
};

} // namespace party
