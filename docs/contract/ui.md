# UI

**Rig + UI** sits on top of Rig (SUDE + ECS). Portable rules: [Rig UI](https://github.com/rigkid/RigWorks/blob/main/docs/ui.md).

This file adds **RigKit** fulfillment notes. UI packs are not Rig. Host floor vs `IMui` vs pack chrome: [seams.md](seams.md).

## Contract vs fulfillment

| Layer | What |
|-------|------|
| **Rig + UI** | Host seam; panels edit ECS/schemas; SUDE phases; no toolkit in Contract-facing components |
| **rigImGui** | Default RigKit UI pack: dock layout, `ImGuiPanel` / `MWindow`, Properties |
| **rigImTui** | Alternate `IMui`: GPU character-grid compositor (cell chrome over the live GL bed). Same Player/Viewer habit - not a terminal / ggerganov backend. Switch via Preferences > Interface (Chrome row - offered only when the pack is linked) or `--tui` / `--imgui` (`ui.chrome` in settings). `ImGuiPanel` docks are **rigImGui**-only. |
| **ESP web** | MCU keeps **SUDE + POD**; author surface is a browser over the same document ([example-esp32](../../examples/example-esp32)). Does not implement `IMui` / `ImGuiPanel`. |

Portable UI description is **data** (sections bound to ECS / property paths). Toolkits (`rigImGui`, `rigImTui`, ESP web) are **fulfillments** of that map - not a second scene graph and not per-window packs. Desktop/Pi: engine stores `IMui` for the loop; **author apps hold `Mui*`** from **rigImGui** (`mui()` / `authorMui`). ESP web speaks the document on its SUDE host.

Another UI pack may honor the same Rig + UI rules. Dock chrome is layout, not entity meaning.

## Why UI on ECS

Author/tool surfaces share portable entity data. Skip ECS and you fork Properties, catalogs, and schemas.

**Portable panels:** `CUiPanel` / `CUiGroup` / `CUiControl` / `CUiAction` in **rigComponent**. Creators: `rig::makeUiPanel` / `makeUiControl` / `makeUiAction`. **rigImGui** presents visible panels. Contract import writes the same POD (entity refs resolved from document ids). Layout only arranges views. Running proof: `examples/oscHost --author` Look panel on the `look` entity.

**Properties:** portable datatype rows ([Rig properties](https://github.com/rigkid/RigWorks/blob/main/docs/properties.md)) so any Properties surface can show opt-in fields. RigKit: `sProp` / `GetProperties()` drawn by **rigImGui**.

## When it applies

- Host offers author/tool surfaces through a seam.
- Host honors RigKit’s floor (SUDE + ECS) and speaks Rig POD.
- Show / headless / light embedded hosts omit UI: **Rig** only.

## Contract rules

- UI attaches through a host seam (`IMui` in RigKit).
- Surfaces register by name; visibility can change.
- Input in **Update**; UI present in **Draw** (after app `Draw`); teardown on **Exit**.
- Edit ECS POD / schemas - not a second scene graph.
- No toolkit types inside Contract-facing components.
- `*Ui` packs present textures and editor chrome only: scene rendering (GL shaders, FBOs, `Compositor`, geometry tessellation, `ImDrawList::AddCallback` / `PrimReserve` scene meshes) and SUDE systems live in UI-free CODE packs so Show mode works without `rigImGui` attached. Non-UI CODE packs never hard-include `imgui.h` (optional UI hooks stay behind `#if defined(RIGKIT_HAS_RIGIMGUI)` — **rigImGui** publishes that define `PUBLIC` when linked).

## Non-requirements

No particular UI pack. No particular dock model. No GPU editor on light hosts.

## RigKit fulfillment (**rigImGui**)

| Seam | Role |
|------|------|
| [`IMui`](../../src/core/IMui.h) | Host UI seam for the loop (`chromeId()`, attach / swap). Toolkit chrome stays on `Mui`. [seams.md](seams.md) |
| `rigImGui::mui()` / `authorMui` | Author handle to the ImGui fulfillment — hold this; do not rediscover via `getUiManager()` cast |
| `CUiPanel` / `CUiGroup` / `CUiControl` / `CUiAction` | Portable tool / HUD surfaces in **rigComponent**. **rigImGui** presents visible panels; controls bind `target` + `propertyKey`; actions fire `SEvent`. |
| `attachUiManager` / `detachUiManager` | Attach or omit UI |
| `requestUiChrome` / `registerUiChrome` | Deferred ImGui / ImTui (or other) swap; rebind held `Mui*` in `onUiAttached` |
| `IApp::setWindowVisibility*` | Show windows by name |
| `ImGuiPanel` + `MWindow` | Pack/app ImGui dock panels via `Mui::getWindowManager()` — fulfillment only, not a host `I*` |
| Dock passthrough / central rect | On `Mui` (and TUI for the GL bed) |
| File / export / undo hooks | Author chrome on `IMui` |
| Gizmo / About / Image / Item | Author chrome on `Mui` |
| `Mui::registerFileThumbnailDecoder` | Pack CPU decoders for file-browser Icons (e.g. **rigSvg** `.svg`) — ImGui chrome only |
| File > Open Recent | `IMui::noteRecentFile` + `setRecentFileOpenHandler`; persisted in `rigkit_settings.json` |
| App > Workspace | Named dock layouts (`rigImGui` / `IMui::loadWorkspace`): save/load/delete `data/user/workspaces/<name>.ini` (docks + window visibility); active name in `rigkit_settings.json`; startup restores the session autosave, presets seed only the first session. A `[RigVisibility]` section hides every registered window, then shows only names marked visible. Visibility-only files (no `[Docking]`) re-seed docks from the workspace dock builder for that name. |
| [`IMui::progress()`](../../src/core/util/Progress.h) | Progress chrome (status bar or floating); null when UI detached |

### Standard chrome

Findable host / pack window entry points (open the file, do not invent a parallel panel):

| Entry | Register / open | File |
|-------|-----------------|------|
| Toolbar | `IMui::registerToolAction` | `Mui` tool rail (`panel::kToolbar`) |
| Basic slot windows | `Mui::registerPanelSlot(panel::kBrushes, ...)` | `PanelIds.h`, `SlotPanel.*` |
| Camera View | `registerCameraViewMenu` / `openCameraView` | `CameraViewWindow.*` |
| Ortho views | existing helpers | `OrthoViewWindow.*` |
| Host Layers | `Mui::addHostPanel(HostPanel::Layers)` | `LayersWindow.*` |
| Host Scene | `Mui::addHostPanel(HostPanel::Scene)` | `SceneWindow.*` |
| Stack / Layers chrome | row + footer helpers (preview, mask, fold, footer icons) | `StackListChrome.*`, `LayerEyeLock.*` |

Domain Layers panels (`PlotterLayersPanel`, `PpLayersWindow`) stay in their `*Ui` packs and call `StackListChrome`. The Windows panel groups docks by `ImGuiPanel::getCategory()`.

### Window naming and slot registration

ImGui dock panels in **rigImGui** use a three-tier ID convention (`Title###<scope>.<id>`) so display titles can change without breaking saved layouts and packs do not collide:

- **`Title###host.<role>`** - shared host basic windows (`PanelIds.h`: `panel::kToolbar`, `panel::kBrushes`, `panel::kBrushSettings`, `panel::kColor`, `panel::kLibrary`, `panel::kTools`). Packs register content into them with `Mui::registerPanelSlot(windowName, PanelSlot{...})`; one available slot draws directly, and two or more become tabs inside that window.
- **`Title###doc.<id>`** - open document tabs (`panel::kDocIdPrefix`), listed under View > Windows > Documents.
- **`Title###<pack>.<panel>`** - domain-only panels owned by one pack (for example `Adjustments###pixelplotter.adjustments`).

### Progress

Author chrome for long jobs (export, load, connect). Portable meaning is plain fields on [`Progress`](../../src/core/util/Progress.h) - title, label, fraction (`< 0` = indeterminate), cancel flag. Apps call through `IMui::progress()` (not a process singleton).

```cpp
if (auto* p = ui->progress()) {
	p->begin("Exporting layers", 80);
	// ... per step:
	p->tick("Layer 3 / 80");
	p->finish("Export complete");
}
```

**rigImGui** draws the bar in the status strip by default, or a centered floating window when Preferences > Progress In Status Bar is off. Auto-hide after finish is configurable. Show mode detaches UI so `progress()` is null.

Layout persistence next to the exe is fulfillment. Core must not include a UI toolkit - only `IMui`.

## Coordinates and HiDPI

| Space | Owner |
|-------|--------|
| Window / framebuffer | Host |
| UI / mouse | **rigImGui** (or other UI pack) |
| Content / bed | App + `View2D` |

## Compliance

**Rig + UI:** Honor Rig + the rules above.  
**Rig:** omit UI.

See [Rig honors](https://github.com/rigkid/RigWorks/blob/main/docs/honors.md), [distribution.md](distribution.md), [README.md](README.md).
