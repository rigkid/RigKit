#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// Forward declarations
namespace rigkit {
class RigKitEngine;
class Progress;
class UndoStack;
} // namespace rigkit

namespace rigkit {

// Notification types
enum class NotificationType { Info, Success, Warning, Error };

/**
 * @brief Host seam for Rig + UI (no UI toolkit in core).
 * @details Surfaces edit ECS/schemas through this seam. Default UI pack is
 * rigImGui. Show/headless/embedded hosts omit UI and remain Rig-compliant.
 * @see docs/contract/seams.md
 * @see docs/contract/ui.md
 * @see https://github.com/rigkid/RigWorks/blob/main/docs/ui.md
 */
class IMui {
  public:
	using FileDialogCallback = std::function<void(const std::string& path)>;

	/** @brief CPU RGBA for a file-browser Icons tile. Packs fill this off-thread. */
	struct FileThumbnailPixels {
		int w = 0;
		int h = 0;
		std::vector<std::uint8_t> rgba;
	};

	/**
	 * @brief Decode one file to a thumbnail raster (long edge <= maxEdge).
	 * @details UTF-8 path. Called on a worker thread. Return false to skip.
	 */
	using FileThumbnailDecoder =
		std::function<bool(const std::string& path, int maxEdge, FileThumbnailPixels& out)>;

	virtual ~IMui() = default;

	// Core UI hooks
	virtual void init() = 0;
	virtual void shutdown() = 0;
	virtual void handleInput() = 0;
	virtual void render() = 0;
	virtual void setRigKitEngine(RigKitEngine* engine) = 0;

	/**
	 * @brief Present / chrome id for this fulfillment (e.g. "imgui", "tui").
	 * @details Host may swap fulfillments via RigKitEngine::requestUiChrome.
	 * Not an ImGuiStyle theme - a compositor / toolkit choice.
	 */
	virtual const char* chromeId() const { return "none"; }

	// Engine access
	virtual RigKitEngine* getRigKitEngine() const = 0;

	// Window visibility management
	virtual void setWindowVisibility(const std::string& windowName, bool visible) = 0;
	virtual void setWindowVisibilityAll(bool visible) = 0;
	virtual bool getWindowVisibility(const std::string& windowName) const = 0;
	virtual std::vector<std::string> getAllWindowNames() const = 0;

	/**
	 * @brief Save the current dock layout and window visibility as a named workspace.
	 * @details Default no-op (headless / detached UI). rigImGui writes
	 * `data/user/workspaces/<name>.ini`.
	 */
	virtual bool saveWorkspace(const std::string& name, bool notify = true) {
		(void)name;
		(void)notify;
		return false;
	}

	/**
	 * @brief Apply a named workspace at the next frame (docks + visibility).
	 * @details When the file has `[RigVisibility]`, hide every registered window
	 * then show only those marked visible. Visibility-only files (no `[Docking]`)
	 * re-seed docks from the workspace dock builder registered for that name.
	 */
	virtual bool loadWorkspace(const std::string& name, bool notify = true) {
		(void)name;
		(void)notify;
		return false;
	}

	/** @brief Active workspace name, or empty when the session layout is unnamed. */
	virtual std::string currentWorkspace() const { return {}; }

	/**
	 * @brief When true, dock central node shows the GL framebuffer (plot bed).
	 * @details Default off so non-plot apps keep a solid dock fill. rigImGui
	 * maps this to ImGuiDockNodeFlags_PassthruCentralNode.
	 */
	virtual void setDockPassthroughCentral(bool enabled) { (void)enabled; }
	virtual bool dockPassthroughCentral() const { return false; }

	/**
	 * @brief Window-client rect of the empty central dock (GL bed) when valid.
	 * @details Origin is the window client top-left (same space as GLFW cursor).
	 * One-frame lag is normal: dock layout updates during UI render after Draw.
	 * @return false if unavailable (caller falls back to full window).
	 */
	virtual bool centralViewRect(float& outX, float& outY, float& outW, float& outH) const {
		(void)outX;
		(void)outY;
		(void)outW;
		(void)outH;
		return false;
	}

	/**
	 * @brief Bind app/document undo history for Edit menu and shortcuts.
	 * @details Stack lives outside UI (app or pack). Null clears the bind.
	 */
	virtual void setUndoStack(UndoStack* stack) { (void)stack; }
	virtual UndoStack* undoStack() const { return nullptr; }

	/**
	 * @brief Enter/leave Edit Mode (author panels visible when ON).
	 * @details Transient UI state. Whether the feature exists at all is the
	 * engine's call - RigKitEngine::enableEditMode(bool), off by default - so
	 * this is a no-op for apps that never opted in.
	 */
	virtual void setEditMode(bool enabled) { (void)enabled; }
	virtual bool editMode() const { return false; }

	/**
	 * @brief Request an open-file path (async; callback on confirm).
	 * @param filters Extension filters for the fulfillment (e.g. ".rig", ".svg").
	 *        Fulfillments always also offer `.*` (all files) in the type combo.
	 */
	virtual void openFileDialog(const std::string& title, std::vector<std::string> filters,
								FileDialogCallback onSelected) {
		(void)title;
		(void)filters;
		(void)onSelected;
	}

	/**
	 * @brief Request a save-file path (async; callback on confirm).
	 * @param defaultName Pre-filled file name (Save As / Export suggest the document stem).
	 */
	virtual void saveFileDialog(const std::string& title, std::vector<std::string> filters,
								FileDialogCallback onSelected,
								const std::string& defaultName = {}) {
		(void)title;
		(void)filters;
		(void)onSelected;
		(void)defaultName;
	}

	/**
	 * @brief Request a folder path (async; callback on confirm).
	 * @param startDir Directory the browser opens in. Empty keeps the last one.
	 */
	virtual void openFolderDialog(const std::string& title, FileDialogCallback onSelected,
								  const std::string& startDir = {}) {
		(void)title;
		(void)onSelected;
		(void)startDir;
	}

	/**
	 * @brief User-pinned Quick access folders (UTF-8).
	 * @details Host persists these. Pack-owned file browsers seed from here
	 * and push back through setFileDialogPinnedFolders.
	 */
	virtual std::vector<std::string> fileDialogPinnedFolders() const { return {}; }

	/**
	 * @brief Replace pinned Quick access folders and persist them.
	 */
	virtual void setFileDialogPinnedFolders(const std::vector<std::string>& paths) { (void)paths; }

	/**
	 * @brief File-browser view: "icons" or "details". Empty if unknown.
	 */
	virtual std::string fileDialogView() const { return {}; }

	/**
	 * @brief Set file-browser view ("icons" / "details") and persist it.
	 */
	virtual void setFileDialogView(const std::string& mode) { (void)mode; }

	/**
	 * @brief Register a CPU decoder for file-browser Icons (e.g. `.svg`).
	 * @details Extension is case-insensitive (`.svg` / `svg`). Re-register replaces.
	 * Default IMui is a no-op so headless hosts ignore it. Packs register from
	 * `setup()` and `onUiAttached()`.
	 */
	virtual void registerFileThumbnailDecoder(const std::string& extension,
											  FileThumbnailDecoder decoder) {
		(void)extension;
		(void)decoder;
	}

	/**
	 * @brief Register a File menu row above Export (e.g. New / Open / Save).
	 * @param label Menu label (e.g. "Open...").
	 * @param action Invoked when the item is chosen.
	 * @param shortcut Optional chord shown in the menu (display only unless the
	 *        pack also binds it on the fulfillment shortcut manager).
	 * @param group Optional submenu label. Empty = top-level row; non-empty nests
	 *        under that label. Registrars supply hooks only; chrome draws.
	 */
	virtual void registerFileAction(const std::string& label, std::function<void()> action,
									const std::string& shortcut = {},
									const std::string& group = {}) {
		(void)label;
		(void)action;
		(void)shortcut;
		(void)group;
	}

	/**
	 * @brief Register an app-menu row (product actions; Preferences / Quit stay host-owned).
	 * @param label Menu label (e.g. "Import Options...").
	 * @param action Invoked when the item is chosen.
	 * @param shortcut Optional chord shown in the menu (display only unless also bound).
	 * @param group Optional submenu label. Empty = top-level; non-empty nests under it.
	 */
	virtual void registerAppAction(const std::string& label, std::function<void()> action,
								   const std::string& shortcut = {},
								   const std::string& group = {}) {
		(void)label;
		(void)action;
		(void)shortcut;
		(void)group;
	}

	/**
	 * @brief Record a successfully opened/saved document path for File to Open Recent.
	 * @details Newest first; duplicates move to the front. No-op when path is empty.
	 */
	virtual void noteRecentFile(const std::string& path) { (void)path; }

	/** @brief Clear the Open Recent list. */
	virtual void clearRecentFiles() {}

	/**
	 * @brief Handler invoked when the user picks a File to Open Recent entry.
	 * @details Apps/packs that own document load register here (e.g. load .rig).
	 */
	virtual void setRecentFileOpenHandler(std::function<void(const std::string& path)> handler) {
		(void)handler;
	}

	/**
	 * @brief Register a File to Export menu row (packs add formats; host owns PNG).
	 * @param label Menu label (e.g. "SVG...").
	 * @param action Invoked when the item is chosen.
	 */
	virtual void registerExportAction(const std::string& label, std::function<void()> action) {
		(void)label;
		(void)action;
	}

	/**
	 * @brief Register a Toolbar rail tool (packs replace default gizmo entries when non-empty).
	 * @param id Stable id (e.g. "tool.selection").
	 * @param label Display name (Shortcuts panel / rail tooltip).
	 * @param shortcut Optional chord shown beside the name (display only unless also bound).
	 * @param isActive Optional; when set, the rail marks the tool as current.
	 * @param action Invoked when the tool is chosen.
	 * @param icon Optional icon glyph for the Toolbar rail (e.g. an IconFont
	 *        codepoint such as `ICON_FA_PEN`). Empty draws the label text.
	 * @param group Optional flyout group (e.g. "pen"). Toolbar rows sharing a
	 *        group collapse to one rail button: click arms the remembered /
	 *        active member, hold or right-click opens the member flyout.
	 */
	virtual void registerToolAction(const std::string& id, const std::string& label,
									const std::string& shortcut, std::function<bool()> isActive,
									std::function<void()> action, const std::string& icon = {},
									const std::string& group = {}) {
		(void)id;
		(void)label;
		(void)shortcut;
		(void)isActive;
		(void)action;
		(void)icon;
		(void)group;
	}

	/**
	 * @brief Register an Edit menu row after Undo/Redo (e.g. Delete).
	 * @param label Menu label (e.g. "Delete").
	 * @param shortcut Optional chord shown in the menu (display only unless also bound).
	 * @param isEnabled Optional; when set, disables the item when false.
	 * @param action Invoked when the item is chosen.
	 * @param group Optional submenu label. Empty = top-level; non-empty nests under it.
	 */
	virtual void registerEditAction(const std::string& label, const std::string& shortcut,
									std::function<bool()> isEnabled, std::function<void()> action,
									const std::string& group = {}) {
		(void)label;
		(void)shortcut;
		(void)isEnabled;
		(void)action;
		(void)group;
	}

	/**
	 * @brief Register an Image menu row (image/canvas operations, e.g. Image Size).
	 * @details The host draws a top-level Image menu between Edit and View only
	 *        when at least one row is registered. Same row shape as
	 *        `registerEditAction`; re-registering the same label + group replaces.
	 * @param label Menu label (e.g. "Image Size...").
	 * @param shortcut Optional chord shown in the menu (display only unless also bound).
	 * @param isEnabled Optional; when set, disables the item when false.
	 * @param action Invoked when the item is chosen.
	 * @param group Optional submenu label. Empty = top-level; non-empty nests under it.
	 */
	virtual void registerImageAction(const std::string& label, const std::string& shortcut,
									 std::function<bool()> isEnabled, std::function<void()> action,
									 const std::string& group = {}) {
		(void)label;
		(void)shortcut;
		(void)isEnabled;
		(void)action;
		(void)group;
	}

	/**
	 * @brief Register an Item menu row (page-item operations, e.g. Duplicate).
	 * @details The host draws a top-level Item menu between Edit and Image only
	 *        when at least one row is registered. Same row shape as
	 *        `registerEditAction`; re-registering the same label + group replaces.
	 */
	virtual void registerItemAction(const std::string& label, const std::string& shortcut,
									std::function<bool()> isEnabled, std::function<void()> action,
									const std::string& group = {}) {
		(void)label;
		(void)shortcut;
		(void)isEnabled;
		(void)action;
		(void)group;
	}

	/**
	 * @brief Register a View menu row (e.g. Pages, or Camera faces under @p group).
	 * @param label Menu label.
	 * @param action Invoked when the item is chosen.
	 * @param shortcut Optional chord shown in the menu (display only unless also bound).
	 * @param group Optional submenu label. Empty = top-level; non-empty nests under it.
	 * @param isChecked Optional; when set, the menu row shows a checkmark when true.
	 */
	virtual void registerViewAction(const std::string& label, std::function<void()> action,
									const std::string& shortcut = {},
									const std::string& group = {},
									std::function<bool()> isChecked = {}) {
		(void)label;
		(void)action;
		(void)shortcut;
		(void)group;
		(void)isChecked;
	}

	/**
	 * @brief Bind a named keyboard shortcut (Shortcuts panel + fulfillment input).
	 * @param id Stable id (e.g. "view.reload"). Re-register replaces the action.
	 * @param label Display name (e.g. "Reload").
	 * @param chord Menu-style chord (e.g. "Ctrl+R"). Empty leaves the key unbound.
	 * @param action Invoked when the chord is pressed.
	 */
	virtual void registerShortcut(const std::string& id, const std::string& label,
								  const std::string& chord, std::function<void()> action) {
		(void)id;
		(void)label;
		(void)chord;
		(void)action;
	}

	/**
	 * @brief Gizmo op (Select V, Move W, Rotate E, Scale R).
	 * @details Toolbar rail rows show when Edit Mode is on or a gizmo drawer is set.
	 * Registered tool actions replace them. Rulers and 2D handles show for a
	 * bound content view or Edit Mode.
	 */
	enum class GizmoOp { Select, Translate, Rotate, Scale };
	virtual void setGizmoOp(GizmoOp op) { (void)op; }
	virtual GizmoOp gizmoOp() const { return GizmoOp::Select; }

	/**
	 * @brief Optional About dialog intro (Help to About). Empty = default blurb + app.json.
	 * @details Header is always "RigKit" plus `rigkit::version()`. Empty intro keeps the
	 * host blurb, then app name / version / description / license. Pass a non-empty
	 * string to replace the intro block (not the RigKit header).
	 */
	virtual void setAboutIntro(std::string text) { (void)text; }
	virtual const std::string& aboutIntro() const {
		static const std::string empty;
		return empty;
	}

	/**
	 * @brief Progress chrome (status bar or floating). Null when UI is detached.
	 * @details Thread-safe begin / tick / finish. Show mode to nullptr (Rig only).
	 */
	virtual Progress* progress() { return nullptr; }

	/**
	 * @brief One character on the monitor grid (character-grid chrome).
	 * @details `x,y` is the cell top-left in window pixels, Y down. `w,h` is the cell.
	 */
	struct MonitorGlyph {
		char32_t ch = 0;
		float x = 0.f;
		float y = 0.f;
		float w = 0.f;
		float h = 0.f;
	};

	/**
	 * @brief Copy non-space monitor cells into @p out, up to @p cap.
	 * @return How many glyphs were written. 0 when this chrome is not a cell grid.
	 */
	virtual int copyMonitorGlyphs(MonitorGlyph* out, int cap) const {
		(void)out;
		(void)cap;
		return 0;
	}
};

} // namespace rigkit
