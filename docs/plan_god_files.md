# God-file audit and refactor plan

Living plan for splitting true God files, eliminating single-TU rebuild bottlenecks, and closing `*Ui` pack boundary leaks across the RigKit host, core submodule packs, host examples, and in-org optional packs.

Related rules: [commandments.md](contract/commandments.md), [seams.md](contract/seams.md), [ui.md](contract/ui.md), [pi-host.md](contract/pi-host.md), [packs_using.md](packs_using.md), [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md).

## Triage criteria

From a full scan of 2,333 first-party source files (excluding `third_party/`, `build/`, and generated trees), 72 files are 1,000+ lines and 17 are 2,000+ lines. Host `src/` is clean (no file reaches 800 lines).

Files are bucketed by RigKit architecture rather than raw line count:

- **Split (True God file, boundary violation, or rebuild bottleneck):** mixes unrelated subsystems, puts GL texture uploads or scene prep inside a `*Ui` pack, triggers `/bigobj` or wide header rebuild cascades, or buries large integration smoke harnesses inside an example app shell.
- **Defer (Moderate split candidate):** one domain that grew large; worth splitting for incremental build ergonomics when actively working in that pack.
- **Leave alone (Cohesive long file):** single clear owner with narrow include fan-out; splitting adds boilerplate without meaningful rebuild or clarity gains.

**Rule on the "how":** fix ownership, seams, hot headers, and giant dispatch switches *first* — never mechanically shard one God class or one giant switch into N `.cpp` files that all still include the same 50 headers or duplicate the same fields. §1.1 proved this: moving codecs to their natural owning packs eliminated the bottleneck and made half of §1.2 obsolete.

```mermaid
flowchart LR
  subgraph phase1 [Phase 1: Core Submodules]
    CS[rigSystems ComponentSerializers - done]
    CI[rigProject ContractImport - done]
    MUI[rigImGui Mui]
  end

  subgraph phase2 [Phase 2: Ui Boundary Fixes]
    PUI[rigPixelUi PixelUi]
    PMV[rigPlotterUi PlotterMainView]
  end

  subgraph phase3 [Phase 3: Host Examples]
    UFO[ufomat app and FontFind]
    EXS[pixelEditor and svgEditor smokes]
    KS[example-kicadSch SchDoc - defer]
  end

  subgraph phase4 [Phase 4: Optional Domain Packs]
    PFX[rigPixelFx Settings and Options]
    LAY[rigLayout LayoutCompose]
    DXF[rigDxf DxfLoader]
    VEC[rigPlotter VectorDoc and PdfEmit]
    PIP[rigPlotProcessors PipelineRunner]
    NOD[rigNodeEditor NodeEditorWindow]
  end

  phase1 --> phase2
  phase1 --> phase3
  phase2 --> phase4
```

## Phase 1: Core submodule packs

Highest host-wide leverage: every RigKit app links these packs. Neither `rigSystems` (§1.1) nor `rigProject` (§1.2) sets `/bigobj` anymore; `Mui.h` is the hottest UI header remaining in Phase 1.

### 1.1 `rigSystems` serializer rebuild bottleneck

- [x] Split `packs/rigSystems/src/ComponentSerializers.cpp` (was 2,888 lines; pulls in ~52 `rigComponent` headers in one TU).
- **Outcome (supersedes the four-TU split):** pack-natural codec ownership. `ComponentSerializerRegistry` lives on `MEcs` (`src/ecs/`). **rigSystems** keeps the true 2D/spatial/sketch floor only (no `/bigobj`). 3D scene codecs moved to **rig3D**; mesh-edit to **rigMeshEdit**; UI to **rigGui**; paint to **rigColorspace**. Domain packs register via `ecs->serializers()`. Consumers of **rigRender3D** / **rigMeshEdit** / **rigManifold** must `registerPack` **rig3D**.

### 1.2 `rigProject` `ContractImport.cpp` cleanup

- [x] Slim `packs/rigProject/src/ContractImport.cpp` (was 1,107 lines / 53 includes after §1.1, down from 1,571; now 500 lines / 21 includes, no per-pack `/bigobj`).
- **Outcome:**
  - Deleted dead floor-path leftovers (`meshFromPoints2`, `meshFromContract`, `importSplineAndNurbs`, `readPageEdges`, unused `kPi`/`kTwoPi`) and 17 unused component `#include`s.
  - Added `PendingEnvironmentHdri` resolution (`resolveEnvironment` / `clearPendingEnvironment`) to `packs/rig3D/src/SceneSerializers.cpp` and dropped duplicate `CRenderMaterial` / `CRenderEnvironment` attachment + `pendingAlbedo` / `pendingHdri` from `ContractImport.cpp` (kept only the 2D `CDrawStyle` albedo fallback for `rig.render.material`).
  - Added `PendingUiRefs` resolution (`resolveUiRefs` / `clearPendingUiRefs`) to `packs/rigGui/src/UiSerializers.cpp`, wired `rigGui` into `tools/contract_smoke` and `rigImGui::setup()`, and dropped `#include "CUiPanel.h"` + the manual `CUiPanel`/`CUiGroup`/`CUiControl`/`CUiAction` hydration loop from `ContractImport.cpp` (kept `ContractImportResult` UI report rows).
  - Unified JSON parsing on `ordered_json` (dropping double `nlohmann::json` + `ordered_json` template instantiation), extracted `ContractProperties.cpp` (122 lines, 5 includes, zero JSON/scene headers) and `ContractScenePostPass.cpp` (157 lines, 16 includes, zero JSON headers), and kept `ContractImport.h` as the sole public header.
  - Removed the per-pack `/bigobj` / `-Wa,-mbig-obj` / `-bigobj` block from `packs/rigProject/CMakeLists.txt` (GCC Debug object section count dropped to 41,050 on `ContractImport.cpp.obj`, below `rigSystems` `ComponentSerializers.cpp.obj` at 45,247 and well under MSVC's 65,279 limit; GNU-on-Windows remains covered by `rigkit`'s PUBLIC `-Wa,-mbig-obj`).
- Leave `packs/rigProject/src/rig/pages.h` (783 lines) header-only unless app compile times justify requiring a `rigProject` link and moving `pages_detail` bodies to `pages.cpp`.

### 1.3 `rigImGui` `Mui` class and hot header

- [ ] Slim `packs/rigImGui/src/Mui.h` (798 lines, ~75 member fields, 14 `#include "Mui.h"` TUs plus downstream consumers via `rigImGui.h`) and split `packs/rigImGui/src/Mui.cpp` (2,810 lines, ~57 includes).
- **Why pure `.cpp` sharding is not enough:** moving `Mui::*` method bodies into 4 `.cpp` files while leaving all 75 fields and value-member headers (`FileDialogs.h`, `StatusBar.h`, `ShortcutManager.h`, `TtfKern.h`, `Rulers.h`, `HostMenuBar.h`, `SlotPanel.h`) inside `Mui.h` does not stop rebuild cascades when private UI state changes.
- **How (slim the header and ownership first, then split `.cpp`):**
  1. **Cut `Mui.h` include fan-out:**
     - Extract `UiPrefs`, `HostPanel`, `Notification`, and `Modal` into `packs/rigImGui/src/UiPrefs.h`, and extract `GizmoOp` into a tiny `GizmoOp.h` so `Handle2D.h` drops `#include "Mui.h"`.
     - Remove `#include "HostMenuBar.h"` (already held by `std::unique_ptr`), `#include "Rulers.h"` (moves to `UiPrefs.h`), `#include "SlotPanel.h"` (forward-declare `SlotPanel` / `PanelSlot`), and `#include "core/json.h"` (unused in `Mui.h`).
     - Check whether `rigImGui.h` can forward-declare `Mui` for callers that only register the pack.
  2. **Move self-contained state off `Mui`:**
     - Move `MSettings` file-browser persistence (`recentFiles`, `pinnedFolders`, `fileBrowserView`, `fileBrowserHidden`, lines 1776 to 1943) onto `FileDialogs` (which already owns the dialog state) instead of a `MuiFileBrowserPrefs.cpp` shard.
     - Move private tool-rail hold/flyout state and workspace staging fields behind `std::unique_ptr` sub-objects (or `Mui::Impl`) so edits do not dirty `Mui.h`.
  3. **Split remaining `Mui.cpp` subsystems** (following `MuiWorkspaces.cpp`) and list them in `packs/rigImGui/CMakeLists.txt`:
     - `MuiToolRail.cpp` (`hasActiveToolRail`, `dockToolRail`, `renderToolRail`)
     - `MuiStatusBar.cpp` (status bar and progress helpers)
     - `MuiHostPanels.cpp` (`hostPanelTitle`, `ensureHostPanel`, `addHostPanel*`, `setFirstRunHostDockLayout`, `showPreferences`)

## Phase 2: `*Ui` pack boundary violations and mega-panels

Coordinate with [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md) where texture handles cross into `rigRendering`.

### 2.1 `rigPixelUi` state and include cleanup (supersedes `rigPixelPlotterUi`)

- [x] Replace the 9,825-line `rigPixelPlotterUi/src/PixelPlotterPanel.cpp` monolith: `packs/rigPixelUi` already ships modular panel TUs, a 176-line `PixelStepUiRegistry` (`StepUiGenerate/Image/Draw/Codex/Isf`), and zero `U_gladGlfw.h` / raw GL calls.
- [ ] Finish cleaning the remaining `rigPixelUi` God-class and include smells:
  1. **Trim copy-pasted includes:** `PixelUi.cpp` (2,261 lines), `PixelPanels.cpp` (1,764 lines), `PixelDocumentView.cpp` (1,268 lines), and `PixelTools.cpp` (279 lines) all repeat the same ~65-line `#include` preamble. Reduce each TU to only what it uses.
  2. **Break up `PixelUi.h` (558 lines, ~120 fields):** group unrelated tool/panel state into cohesive owned structs (`CropToolState`, `XformToolState`, `SelectionToolState`, `BrushPanelState`, `GenImagePanelState`, `PixelSessionManager`) so editing one tool does not rebuild every `rigPixelUi` TU.
  3. **Move remaining CPU-raster/texture helpers out of `*Ui`:** move `makeThumbTex` (CPU nearest-neighbor downsample + upload, currently inline in `PixelUiInternal.h`) and floating-selection overlay texture upload (`m_selOverlayTex` in `PixelDocumentView.cpp`) into `rigImage` / `rigPixel` so `rigPixelUi` only holds `TextureHandle`s and draws via `PresentImage.h`.

### 2.2 `rigPlotterUi` bed view and toolpath panels

- [ ] Clean up `packs/rigPlotterUi/src/PlotterMainView.cpp` (2,651 lines), `PlotterToolpath3DPanel.cpp`, and companion `PlotterToolPanel.cpp` (1,728 lines).
- **Boundary and static-cache fixes first (move to `rigPlotter` / `rigImage`):**
  - Replace the **three process-wide static GPU texture caches** in `PlotterMainView.cpp` (`placedImageCache()`, `stampPreviewTexCache()`, `workingRasterTexCache()`) with instanced per-document/per-view caches in `rigPlotter` (violates Commandment 6 instancing and `*Ui` GL boundary). Add a texture-filter helper in `rigImage` so `*Ui` never calls `glBindTexture` / `glTexParameteri`.
  - Move `stampBag` CPU raster + upload (`PlotterMainView.cpp`, lines 473 to 646) to `packs/rigPlotter/src/PlotBedPaintRaster.cpp`.
  - Deduplicate `gcode::preparePreviewPaths` + `plot::buildToolpath3D` (currently called across `PlotterMainView.cpp`, `PlotterToolpath3DPanel.cpp`, `PlotterOutputPanel.cpp`, and `PlotterPipelinePanel.cpp`) into one `rigPlotter` helper (`PlotToolpathOverlay2D.cpp`).
  - Remove `#include "rendering/U_gladGlfw.h"` from **both** `PlotterMainView.cpp` and `PlotterToolpath3DPanel.cpp` (move the `glClearColor`/`glClear` in `PlotterToolpath3DPanel.cpp` lines 817 to 818 into the renderer/FBO path in `rigRender3D` or `rigPlotter`).
- **Slim `PlotterMainView.h` and split TUs inside `packs/rigPlotterUi/src/`:**
  - Extract tool/drag gesture state (~55 fields in `PlotterMainView.h`) into an owned interaction struct, then split:
    - `PlotterMainViewDraw.cpp` (bed presentation stack: sheet, zones, baked path texture, overlays)
    - `PlotterMainViewInteraction.cpp` (rulers, picking, workzone drag, pen/shape tools, gizmos)
    - `PlotterMainView.cpp` (panel shell, selection/undo, menus)
  - Optional follow-up: split `PlotterToolPanel.cpp` into `PlotterToolBrushUi.cpp`, `PlotterToolStampUi.cpp`, `PlotterToolLeadUi.cpp`.

## Phase 3: Host examples and misplaced pack smokes

### 3.1 `ufomat` app and `rigFontComponent` data/code boundary

- [ ] Fix **Commandment 4** violation first: `packs/rigFontComponent/src/FontFind.h` / `FontFind.cpp` live in the `*Component` DATA-ONLY pack but take `MEcs&` and run ECS queries/mutations (`rewriteImportedRefs`, `ensureNames`, `setKernPair`, `findGlyphByUnicode`). Move `FontFind` (and audit `FontCharsets`) into `packs/rigFont` (CODE pack) and update callers.
- [ ] Split [../examples/ufomat/app.cpp](../examples/ufomat/app.cpp) (2,510 lines) into sibling panel TUs under `examples/ufomat/` (or promote reusable font panels into a `rigFontUi` pack if a second app needs them):
  - `GlyphSurfacePanel.cpp` (lines 869 to 1553)
  - `UfomatLayersSlot.cpp` (lines 345 to 719)
  - `GlyphListPanel.cpp` (lines 172 to 338)
  - `FontInfoPanel.cpp` (lines 721 to 867)
  - `KernPanel.cpp` (lines 1795 to 1976)
  - `UfomatPreview.cpp` (`drawShapedPreview`, `drawKernMetricsTable`, `PreviewPanel`, `FeaturesPanel`)
  - `app.cpp` (thin `UfomatApp` bootstrap, UFO open/save, dock wiring)

### 3.2 `example-pixelEditor` and `svgEditor` smoke harnesses

- [ ] Extract `smoke/PixelEditorSmoke.cpp` and `batch/PixelEditorBatch.cpp` out of [../examples/example-pixelEditor/app.cpp](../examples/example-pixelEditor/app.cpp) (1,253 lines; ~910 lines are `runSmoke` and `runBatch`). Migrate pure pack checks into `packs/rigPixel/tools/` over time. Check whether `registerGenerateTool()` (LLM `generate_image` tool wiring) belongs in `rigGenImage` (under `#if defined(RIGKIT_HAS_RIGLLM)`) rather than an example TU so product apps do not copy-paste it.
- [ ] Extract `smoke/SvgEditorSmoke.cpp` out of [../examples/svgEditor/app.cpp](../examples/svgEditor/app.cpp) (1,030 lines; ~660 lines are `runSmoke`), and move the raster trace regression tests (lines 732 to 1022) into the existing `packs/rigTrace/tools/trace_smoke.cpp` per Commandment 7.

### 3.3 `example-kicadSch` document monolith (defer until active work)

- [ ] **Defer** splitting [../examples/example-kicadSch/SchDoc.cpp](../examples/example-kicadSch/SchDoc.cpp) (3,097 lines; `SchDoc.h` is already a 90-line pimpl with zero host-wide rebuild impact, and `app.cpp` is 298 lines).
- **How when actively working on it:** do not churn it into 8 tiny files while it remains a standalone non-ECS prototype. Either split into 3 to 4 coarse units (`SchSexpr.cpp`, `SchKiCadLib.cpp`, `SchRender.cpp`, `SchDoc.cpp`) if it stays an example, or design `rigKicadComponent` PODs + a `rigKicadSch` pack per Commandments 1 and 8 if schematic editing becomes a shared capability.

## Phase 4: Optional domain pack God files

Execute one pack repo per PR, ordered by rebuild and maintenance pain:

- [ ] **`rigPixelFx`:** fix the 4x duplicated effect switches, not just file length.
  1. Split `packs/rigPixelFx/src/PixelEffectSettings.h` (1,558 lines; 27 direct `#include`s across `rigPixelFx` and `rigPixelUi`) into per-family POD headers under `src/settings/` (`SettingsGenerate.h`, `SettingsImage.h`, `SettingsDraw.h`, `SettingsCodex.h`), keeping `PixelEffectSettings.h` as a thin umbrella only for callers that genuinely need all families.
  2. Replace the four parallel giant switches in `packs/rigPixelFx/src/PixelEffectOptions.cpp` (4,527 lines: `defaultOptionsJson`, `encode*`/`decode*`, `appendDriveSlotsForStep`, `flushStepDriveSlots`) with a per-effect descriptor registry (mirroring `PixelStepUiRegistry` in `rigPixelUi`, or deriving drive slots from `GetProperties()` on each `*Settings` POD), registered from per-family TUs (`OptionsGenerate.cpp`, `OptionsImage.cpp`, `OptionsDraw.cpp`, `OptionsCodex.cpp`) plus `PixelEffectLegacyMigrate.cpp`.
- [ ] **`rigPlotter` and `rigPdfWrite`:**
  - In `packs/rigPlotter/src/VectorDoc.h` (593 lines), **replace the 26 direct component `#include`s with forward declarations** wherever methods return `ecs::C*` references — that is the actual rebuild bottleneck for `rigPlotter` and `rigPlotterUi` (pulling nested PODs into `VectorDocTypes.h` alone does not stop the cascade). Then split `VectorDoc.cpp` (2,426 lines) into `VectorDocLayers.cpp`, `VectorDocAssets.cpp`, `VectorDocRasters.cpp`, `VectorDocProjectIo.cpp`, and `VectorDocRebind.cpp` (preferring free `plot::*` functions over growing the `VectorDoc` class).
  - Split `packs/rigPdfWrite/src/PdfEmit.cpp` (2,457 lines) into `PdfEmitPrimitives.cpp`, `PdfEmitText.cpp`, `PdfEmitMarks.cpp`, `PdfEmitPreflight.cpp` (keep preflight pure-data with zero `PDFWriter` / `VarFont` includes), and thin `PdfEmit.cpp`.
- [ ] **`rigDxf`:** split `packs/rigDxf/src/DxfLoader.cpp` (3,544 lines; mixes `dxflib` reader, geometry conversion, path promotion, ASCII writer, and document ops) along clean dependency boundaries: keep `dxflib` headers private to `DxfAdapter.cpp` and `DxfWriter.cpp`, separate `DxfEntityGeom.cpp`, `DxfPathPromote.cpp`, `DxfDocumentOps.cpp`, and thin `DxfLoader.cpp`.
- [ ] **`rigLayout`:** split `packs/rigLayout/src/LayoutCompose.cpp` (3,825 lines) along pipeline stages (`LayoutComposeStyles.cpp`, `LayoutComposeMasters.cpp`, `LayoutComposeWrap.cpp`, `LayoutComposePlace.cpp`, and thin `LayoutCompose.cpp`) with shared UTF-8 / measure helpers in one narrow internal header. Follow up on `LayoutCover.cpp` (1,672) and `LayoutOps.cpp` (1,600) by sub-domain.
- [ ] **`rigPlotProcessors`:** replace the 22-branch `if/else if (id == ...)` chain in `packs/rigPlotProcessors/src/PipelineRunner.cpp` (2,032 lines) with a small static processor handler table (`id -> fn`) populated from processor-family TUs (`PipelineProcessorsGeom.cpp`, `PipelineProcessorsWave.cpp`, `PipelineProcessorsDash.cpp`) plus a narrow `PipelinePathUtil.h` and thin `PipelineRunner.cpp` dispatch.
- [ ] **`rigNodeEditor`:** first fix the **Commandment 6** global (`Metrics g_m;` at file scope in `packs/rigNodeEditor/src/NodeEditorWindow.cpp`, line 68) by moving `Metrics` onto `NodeEditorWindow` (or passing `const Metrics&` per frame); then split `NodeEditorWindow.cpp` (1,635 lines) into `NodeEditorCanvas.cpp`, `NodeEditorMenus.cpp`, and thin `NodeEditorWindow.cpp`.
- [ ] **Defer until actively touching those packs:** `packs/rigTrace/src/Trace.cpp` (4,801; cohesive pipeline — split by stage when editing), `packs/rigVideo/src/WebcamCapture.cpp` (2,122; split `#ifdef _WIN32` MF/VFW vs Linux V4L2), `packs/rigVectorEditor/src/PathEditOps.cpp` (1,743), `packs/rigSvg/src/SvgLoader.cpp` (1,570), `packs/rigPlotter/src/PlotSerializers.cpp` (1,530), `packs/rigRender3D/src/SMeshPresent3D.cpp` (1,511), `packs/rigVectorUi/src/VectorDocumentCommands.cpp` (1,450), `packs/rigAssetUi/src/AssetBrowser.cpp` (1,292), and `packs/rigPlotterUi/src/PlotterResourcesPanel.cpp` (1,289).

## Leave alone (cohesive long files)

Single clear owner and narrow include footprint; do not churn:

- **Host `src/`:** [../src/core/RigKitEngine.cpp](../src/core/RigKitEngine.cpp) (796), [../src/rendering/OpenGLRenderer.cpp](../src/rendering/OpenGLRenderer.cpp) (760), [../src/core/pack/MPack.cpp](../src/core/pack/MPack.cpp) (601)
- **`rigImGui` satellites:** `ImGuiStyleKit.cpp` (866), `Rulers.cpp` (822), `ThumbnailCache.cpp` (746), `HostMenuBar.cpp` (575), `MuiWorkspaces.cpp` (464)
- **Host examples and tools:** `examples/example-stage/app.cpp` (654), `tools/contract_smoke/test_rigProject.cpp` (898), `tools/rigpack.py` (838), `tools/check-invariants.sh` (650)
- **Optional packs:** `rigPixelFx/src/GpuPingPong.cpp` (2,587), `ImageFilters.cpp` (2,186), `IsfShader.cpp` (1,912), `GpuImageFilters.cpp` (1,634), `GpuDrawFilters.cpp` (1,586), `PlateStream.cpp` (1,566), `rigVaseRenderer/src/VaseStroke.cpp` (1,575), `rigPixel/src/PixelSerializers.cpp` (1,506), `rigPixel/src/PixelDoc.cpp` (1,448; pipeline already lives in `PixelPipeline.cpp`), `rigPlotter/src/ToolLeadMotion.cpp` (1,394), `rigAudio/src/rigAudio.cpp` (1,343), `rigOsc/src/rigOsc.cpp` (1,321)

## Verification gate per PR

- Run `tools/format.*` on changed first-party files under `src/`, `examples/`, and `tools/` (never run host format scripts on `packs/` or `third_party/`).
- Run `./tools/check-invariants.sh` and confirm Gate D/H and `*Ui` boundary checks pass.
- Build and run the targeted smoke or example for every touched repo (`tools/contract_smoke`, `examples/oscHost`, `examples/ufomat`, `examples/example-kicadSch`, `examples/example-pixelEditor --smoke`, `examples/svgEditor --smoke`, or the pack's own smoke/example).
- For submodule packs (`rigSystems`, `rigProject`, `rigImGui`), commit inside the submodule first, push, then bump the submodule pointer in RigKit.

