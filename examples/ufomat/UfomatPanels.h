#pragma once

#include <string>

class UfomatApp;

namespace rigkit {
class MEcs;
class Mui;
class MWindow;
namespace font {
struct ShapedRun;
}
} // namespace rigkit

namespace ufomat {

void registerGlyphListPanel(rigkit::MWindow& wm, UfomatApp* app);
void registerGlyphSurfacePanel(rigkit::MWindow& wm, UfomatApp* app);
void registerFontInfoPanel(rigkit::MWindow& wm, UfomatApp* app);
void registerKernPanel(rigkit::MWindow& wm, UfomatApp* app);
void registerPreviewPanels(rigkit::MWindow& wm, UfomatApp* app);
void registerLayersSlot(rigkit::Mui& mui, UfomatApp* app);

void drawShapedPreview(rigkit::MEcs& ecs, const rigkit::font::ShapedRun& run, float sizePx,
					   float heightPx = 0.f);
void drawKernMetricsTable(rigkit::MEcs& ecs, const rigkit::font::ShapedRun& run,
						  std::string* selectLeft = nullptr, std::string* selectRight = nullptr);

} // namespace ufomat
