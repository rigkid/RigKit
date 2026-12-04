#pragma once

namespace rigkit {

class IRenderer;

/**
 * @brief Corner FPS readout on the host 2D present path.
 * @details Call after Draw systems and before `IRenderer::endFrame`. Draws
 * `fps` from `RigKitEngine::getCurrentFrameRate`. Does not sample time and
 * does not read GLFW. No-op when `fps` is 0. Uses `IRenderer` filled text
 * when a font pack (rigVarFont) is attached; otherwise 3x5 bitmap digits.
 * @param fps Frame rate to draw.
 */
void presentFpsOverlay(IRenderer& renderer, int fps);

} // namespace rigkit
