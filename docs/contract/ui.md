# UI

**Rig + UI** sits on top of Rig (SUDE + ECS). Portable rules: [Rig UI](https://github.com/rigkid/RigWorks/blob/main/docs/ui.md).

This file adds **RigKit** fulfillment notes. UI packs are not Rig. Host floor vs `IMui` vs pack chrome: [seams.md](seams.md).

## Contract vs fulfillment

| Layer | What |
|-------|------|
| **Rig + UI** | Host loop seam (`IMui`); panels edit ECS/schemas; SUDE phases; no toolkit in Contract-facing components |
| **rigGui** | Toolkit-free GUI shell pack (zero Dear ImGui / GL / GLFW): `GuiShell` (`CommandRegistry`, `ActiveContext`, `SurfaceRegistry`), canonical `PanelIds.h`, pure `LayerModel.h`, and `GuiJson` for web/remote surfaces |
| **rigImGui** | Default desktop/Pi fulfillment: dock layout, `ImGuiPanel` / `MWindow`, context-aware `SlotPanel` (`Layers`, `Properties`, `Color`, `Brushes`, ...), opt-in `LayerStack` chrome |
| **rigImTui** | Alternate `IMui`: GPU character-grid compositor (cell chrome over the live GL bed) reading the same engine-scoped `GuiShell`. Switch via Preferences > Interface (Chrome row - offered only when the pack is linked) or `--tui` / `--imgui` (`ui.chrome` in settings). `ImGuiPanel` docks are **rigImGui**-only. |
| **ESP web** | MCU keeps **SUDE + POD**; author surface is a browser over the same document ([example-esp32](../../examples/example-esp32)). Does not implement `IMui` / `ImGuiPanel`. |

Portable UI description is **data** (sections bound to ECS / property paths). Toolkits (`rigImGui`, `rigImTui`, ESP web) are **fulfillments** of that map - not a second scene graph and not per-window packs. Desktop/Pi: engine stores `IMui` for the loop; **author apps hold `Mui*`** from **rigImGui** (`rigImGui::mui()`). ESP web speaks the document on its SUDE host.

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
| `rigImGui::mui()` | Author handle to the ImGui fulfillment — hold this; do not rediscover via `getUiManager()` cast |
| `CUiPanel` / `CUiGroup` / `CUiControl` / `CUiAction` | Portable tool / HUD surfaces in **rigComponent**. **rigImGui** presents visible panels; controls bind `target` + `propertyKey`; actions fire `SEvent`. |
| `attachUiManager` / `detachUiManager` | Attach or omit UI |
| `requestUiChrome` / `registerUiChrome` | Deferred ImGui / ImTui (or other) swap; rebind held `Mui*` in `onUiAttached` |
| `IApp::setWindowVisibility*` | Show windows by name |
| `ImGuiPanel` + `MWindow` | Pack/app ImGui dock panels via `Mui::getWindowManager()` — fulfillment only, not a host `I*` |
| Dock passthrough / central rect | On `Mui` (and TUI for the GL bed) |
| File / export / undo / dialog hooks | Toolkit-free `GuiShell` (`rigGui`, via `guiShell(engine)` or `Mui` wrappers) |
| Active document context | `GuiShell::setActiveContext(domain, docId)` / `Mui::setActiveContext` drives domain-scoped `SlotPanel`s, tool rail, and menus |
| Gizmo / About / Image / Item | Author chrome on `Mui` (Image/Item actions stored on `GuiShell::commands()`) |
| `Mui::registerFileThumbnailDecoder` | Pack CPU decoders for file-browser Icons (e.g. **rigSvg** `.svg`) — ImGui chrome only |
| File > Open Recent | `GuiShell::commands().noteRecentFile` / `Mui::noteRecentFile` + `setRecentFileOpenHandler`; persisted in `rigkit_settings.json` |
| App > Workspace | Named dock layouts (`rigImGui` / `Mui::loadWorkspace`): save/load/delete `data/user/workspaces/<name>.ini` (docks + window visibility); active name in `rigkit_settings.json`; startup restores the session autosave, presets seed only the first session. A `[RigVisibility]` section hides every registered window, then shows only names marked visible. Visibility-only files (no `[Docking]`) re-seed docks from the workspace dock builder for that name. |
| [`IMui::progress()`](../../src/core/util/Progress.h) | Progress chrome (status bar or floating); null when UI detached |

### Standard chrome

Findable host / pack window entry points (open the file, do not invent a parallel panel):

| Entry | Register / open | File |
|-------|-----------------|------|
| Toolbar | `GuiShell::commands().registerToolAction` / `Mui::registerToolAction` | `Mui` tool rail (`panel::kToolbar`) |
| Shared slot windows | `Mui::registerPanelSlot(panel::kLayers / kProperties / kColor / kBrushes, ...)` | `PanelIds.h` (`rigGui`), `SlotPanel.*` |
| Resources window | `Mui::registerPanelSlot(panel::kResources, ...)` plus `ResourcesWindow::registerAction` for its menus | `ResourceModel.h` (`rigGui`), `ResourceTable.*`, `ResourcesWindow.*` |
| Camera View | `registerCameraViewMenu` / `openCameraView` | `CameraViewWindow.*` |
| Ortho views | existing helpers | `OrthoViewWindow.*` |
| Host Layers | `Mui::addHostPanel(HostPanel::Layers)` (fallback ECS slot on `panel::kLayers`) | `LayersWindow.*` |
| Host Properties | `Mui::addHostPanel(HostPanel::Properties)` (fallback ECS slot on `panel::kProperties`) | `PropertiesWindow.*` |
| Host Scene | `Mui::addHostPanel(HostPanel::Scene)` | `SceneWindow.*` |
| Unified LayerStack chrome | opt-in header + `[eye][lock][name]` top=front body + pinned footer | `LayerStack.*`, `LayerModel.h` (`rigGui`), `StackListChrome.*`, `LayerEyeLock.*` |

Domain Layers panels (`VectorLayersPanel`, `PlotterLayersPanel`, `PixelLayersPanel`, Relay, ufomat) register a domain-scoped slot on `panel::kLayers` and draw through `LayerStack` instead of creating standalone `ImGuiPanel("Layers")` windows. The Windows panel groups docks by `ImGuiPanel::getCategory()`.

### Window naming and slot registration

ImGui dock panels in **rigImGui** use canonical IDs from `packs/rigGui/src/PanelIds.h` so display titles can change without breaking saved layouts and packs do not collide:

- **Shared host slot docks** - `panel::kLayers` (`"Layers"`), `panel::kProperties` (`"Properties"`), and `Title###host.<role>` (`panel::kToolbar`, `panel::kBrushes`, `panel::kBrushSettings`, `panel::kColor`, `panel::kLibrary`, `panel::kResources`, `panel::kTools`). Packs register content into them with `Mui::registerPanelSlot(windowName, PanelSlot{...})`; slots carry an optional `contextDomain` matched against `GuiShell::activeContext()`, and host fallback slots (`isFallback = true`) automatically step aside when a domain slot is active. `panel::kResources` is the Resources window: it lists the document's assets (`CAssetRef` rows, snippets, live inputs) with a status LED; the app builds `ResourceRowDesc` rows and registers its menu entries with `ResourcesWindow::registerAction`, and the row context menu reuses the window's Resource menu.
- **`Title###doc.<id>`** - open document tabs (`panel::kDocIdPrefix`), listed under View > Windows > Documents. Focusing a document tab calls `Mui::setActiveContext(domain, docId)`.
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

**rigImGui** draws the bar in the status strip by default, or a centered floating window when Preferences > Progress In Status Bar is off. Indeterminate marquees restart at the left edge on each `begin()`. Auto-hide after finish is configurable. Show mode detaches UI so `progress()` is null.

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
