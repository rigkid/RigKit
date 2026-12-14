#pragma once

#include <string>
#include <vector>

namespace rigkit {
class RigKitEngine;
class Progress;
} // namespace rigkit

namespace rigkit {

/// Severity tint for host notifications (shared across UI fulfillments).
enum class NotificationType { Info, Success, Warning, Error };

/**
 * @brief Host loop/present seam for Rig + UI (no UI toolkit in core).
 * @details Engine drives the loop, chrome swaps, progress bar, named-surface
 *          visibility, and central-dock GL bed rect through this slim seam.
 *          Author menus, tools, shortcuts, dialogs, workspaces, undo binding,
 *          and active document context live in the toolkit-free `rigGui` pack
 *          (`GuiShell`), fulfilled by `rigImGui`, `rigImTui`, and `rigWebUi`.
 *          Show/headless/ESP32 hosts omit UI completely and remain Rig-compliant.
 * @see docs/contract/seams.md
 * @see docs/contract/ui.md
 */
class IMui {
  public:
	virtual ~IMui() = default;

	// Core UI loop hooks
	virtual void init() = 0;
	virtual void shutdown() = 0;
	virtual void handleInput() = 0;
	virtual void render() = 0;
	virtual void setRigKitEngine(RigKitEngine* engine) = 0;

	/// Present / chrome id for this fulfillment (e.g. "imgui", "tui").
	virtual const char* chromeId() const { return "none"; }

	/// Owning engine pointer.
	virtual RigKitEngine* getRigKitEngine() const = 0;

	// Named surface visibility (portable show/hide agreement)
	virtual void setWindowVisibility(const std::string& windowName, bool visible) = 0;
	virtual void setWindowVisibilityAll(bool visible) = 0;
	virtual bool getWindowVisibility(const std::string& windowName) const = 0;
	virtual std::vector<std::string> getAllWindowNames() const = 0;

	/// Progress chrome (status bar or floating); null when UI is detached.
	virtual Progress* progress() { return nullptr; }

	/// When true, present into the empty central dock (GL bed).
	virtual void setDockPassthroughCentral(bool enabled) { (void)enabled; }
	virtual bool dockPassthroughCentral() const { return false; }

	/// Window-client rect of the empty central dock (GL bed) when valid.
	virtual bool centralViewRect(float& outX, float& outY, float& outW, float& outH) const {
		(void)outX;
		(void)outY;
		(void)outW;
		(void)outH;
		return false;
	}

	/// True when author chrome owns mouse input (panel / popup / active widget).
	virtual bool wantCaptureMouse() const { return false; }

	/// True when author chrome owns keyboard / text input.
	virtual bool wantCaptureKeyboard() const { return false; }
};

} // namespace rigkit
