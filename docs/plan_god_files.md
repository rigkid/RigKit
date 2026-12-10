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
    MUI[rigImGui Mui - done]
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

- [x] Slim `packs/rigImGui/src/Mui.h` (798 to 652 lines, 23 to 17 `#include`s, 67 to 54 member fields) and split `packs/rigImGui/src/Mui.cpp` (2,810 to 1,459 lines, 49 to 34 `#include`s).
- **Outcome:**
  - **Cut `Mui.h` include fan-out:**
    - Extracted `UiPrefs`, `HostPanel`, `Notification`, and `Modal` into `packs/rigImGui/src/UiPrefs.h` (114 lines, 7 includes; `Rulers.cpp` now includes `UiPrefs.h` instead of `Mui.h`).
    - Extracted `GizmoOp` into `packs/rigImGui/src/GizmoOp.h` (8 lines, 0 includes) with `using GizmoOp = rigkit::GizmoOp;` on `Mui` for 100% source compatibility; `Handle2D.h` and `Handle2D.cpp` dropped `#include "Mui.h"`.
    - Extracted `FileThumbnailPixels` and `FileThumbnailDecoder` into `packs/rigImGui/src/FileThumbnailTypes.h` (24 lines, 4 includes; included by `ThumbnailCache.h` and `Mui.h`).
    - Moved `FileDialogs` and `TtfKern` behind `std::unique_ptr` on `Mui`, dropping `#include "FileDialogs.h"` (and transitively `imfilebrowser.h`, `ThumbnailCache.h`, `<filesystem>`, `<thread>`, `<mutex>`, `AppPaths.h`, `UiDpi.h`), `#include "TtfKern.h"`, `#include "HostMenuBar.h"`, `#include "Rulers.h"`, `#include "ImGuiStyleKit.h"`, `#include "core/json.h"`, `#include "core/util/View2D.h"`, `#include "ecs/PropertyReflection.h"`, and `<unordered_map>` from `Mui.h`.
    - Kept `#include "Mui.h"` in `rigImGui.h` (20 sibling pack/example TUs include `rigImGui.h` without `Mui.h` and dereference `Mui*`), and kept `SlotPanel.h` / `StatusBar.h` / `ShortcutManager.h` / `MWindow.h` in `Mui.h` for downstream source compatibility (`rigPlotterUi`, `rigVectorUi`, `rigPixelUi`, `ufomat`).
  - **Moved self-contained state off `Mui`:**
    - Moved `MSettings` file-browser persistence (`recentFiles`, `pinnedFolders`, `fileBrowserView`, `fileBrowserShowHidden`, plus `bindSettings` and automatic sync on dialog changes) onto `FileDialogs`.
    - Moved private tool-rail state (6 fields) into `Mui::ToolRailState` (`std::unique_ptr` with out-of-line deleter in `MuiToolRail.cpp`) and workspace staging state (9 fields plus ImGui `RigVisibility` settings callbacks) into `Mui::WorkspaceState` (`std::unique_ptr` with out-of-line deleter in `MuiWorkspaces.cpp`).
  - **Split `Mui.cpp` subsystems** (registered in `packs/rigImGui/CMakeLists.txt`):
    - `packs/rigImGui/src/MuiToolRail.cpp` (452 lines, 9 includes; owns `ToolRailState` and `IconsFontAwesome5.h`)
    - `packs/rigImGui/src/MuiStatusBar.cpp` (567 lines, 10 includes; status bar, FPS chrome, and progress helpers)
    - `packs/rigImGui/src/MuiHostPanels.cpp` (208 lines, 16 includes; isolates all 12 built-in host panel headers out of `Mui.cpp`)

## Phase 2: `*Ui` pack boundary violations and mega-panels

Coordinate with [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md) where texture handles cross into `rigRendering`.

### 2.1 `rigPixelUi` state and include cleanup (supersedes `rigPixelPlotterUi`)

- [x] Replace the 9,825-line `rigPixelPlotterUi/src/PixelPlotterPanel.cpp` monolith: `packs/rigPixelUi` already ships modular panel TUs, a 176-line `PixelStepUiRegistry` (`StepUiGenerate/Image/Draw/Codex/Isf`), and zero `U_gladGlfw.h` / raw GL calls.
- [x] Finish cleaning the remaining `rigPixelUi` God-class and include smells:
  - **Moved preview/thumbnail/selection upload out of `*Ui`:** added `packs/rigPixel/src/PixelPreviewTex.{h,cpp}` (`makeThumbnailTexture`, `uploadPreviewRgba`, `destroyPreviewTexture`, `updateFloatingSelectionOverlay`); `packs/rigPixelUi/src/` now has zero `Image.h`, `U_gladGlfw.h`, `WebcamCapture.h`, raw GL calls, or CPU pixel upload loops.
  - **Broke up `PixelUi.h`:** slimmed from 558 lines / 16 includes / 157 top-level fields to **454 lines / 11 includes / 33 top-level fields** via owned state structs in `PixelUiState.h` and TU-private `PixelUndoGestureState`.
  - **Trimmed duplicated 81-include preamble:** `PixelUi.cpp` (29), `PixelPanels.cpp` (37), `PixelDocumentView.cpp` (21), `PixelTools.cpp` (9), `PixelBrushPanel.cpp` (22), `PixelColourPanel.cpp` (12). Verified with `example-pixelEditor` + `--smoke`.

### 2.2 `rigPlotterUi` bed view and toolpath panels

- [x] Clean up `packs/rigPlotterUi/src/PlotterMainView.cpp` (2,653 lines, 61 includes), `PlotterToolpath3DPanel.cpp`, and `PlotterMainView.h` (183 lines, 56 direct fields).
- **Outcome:**
  - Moved the three process-wide static GPU texture caches (`placedImageCache`, `stampPreviewTexCache`, `workingRasterTexCache`) into instanced `packs/rigPlotter/src/PlotBedTextureCache.{h,cpp}`, paint-overlay CPU raster/upload into `PlotBedPaintRaster.{h,cpp}`, and shared 2D/3D toolpath overlay prep into `PlotToolpathOverlay2D.{h,cpp}` + `PlotterPreviewPrep.h`.
  - Removed `#include "rendering/U_gladGlfw.h"` and all raw GL calls from `packs/rigPlotterUi/src/` (`PlotterToolpath3DPanel.cpp` uses `Canvas::clear`).
  - Slimmed `PlotterMainView.h` to 148 lines / 10 includes / 19 direct fields and split `PlotterMainView.cpp` into `PlotterMainView.cpp` (828 lines), `PlotterMainViewDraw.cpp` (379 lines), and `PlotterMainViewInteraction.cpp` (1,203 lines). Verified with `example-plotui`.
  - Optional follow-up: split `PlotterToolPanel.cpp` (1,728 lines) into `PlotterToolBrushUi.cpp`, `PlotterToolStampUi.cpp`, `PlotterToolLeadUi.cpp`.

## Phase 3: Host examples and misplaced pack smokes

### 3.1 `ufomat` app and `rigFontComponent` data/code boundary

- [x] Fix **Commandment 4** violation first: moved `FontFind.{h,cpp}` and `FontCharsets.{h,cpp}` (`generateCharset(MEcs&, ...)`) out of data-only `packs/rigFontComponent` into `packs/rigFont` (CODE pack), leaving `rigFontComponent` 100% pure data, and wired `rigFont` into `packs/rigUfo`.
- [x] Split [../examples/ufomat/app.cpp](../examples/ufomat/app.cpp) from 2,508 lines / 57 includes down to **488 lines / 35 includes** across sibling panel TUs (`GlyphSurfacePanel.cpp` 813, `UfomatLayersSlot.cpp` 428, `UfomatPreview.cpp` 294, `KernPanel.cpp` 271, `GlyphListPanel.cpp` 215, `FontInfoPanel.cpp` 174) plus a 30-line forward-declared `UfomatPanels.h`. Verified with `example-ufomat` (`--smoke`, `--smoke-ttf`), `ufo_smoke`, `example-shape`, and `example-fontFace`.

### 3.2 `example-pixelEditor` and `svgEditor` smoke harnesses

- [x] Extracted `smoke/PixelEditorSmoke.cpp` (758 lines), `batch/PixelEditorBatch.cpp` (222 lines), and `PixelEditorGenImageTool.cpp` (183 lines) out of [../examples/example-pixelEditor/app.cpp](../examples/example-pixelEditor/app.cpp), slimming `app.cpp` from 1,253 lines / 56 includes to **133 lines / 25 includes**. (`registerGenerateTool()` stays app-wired because it binds `rigPixel` capture + `rigColibri`/`rigLlm`; a future `rigGenImage` helper would take capture callbacks.) Verified with `example-pixelEditor --smoke`.
- [x] Extracted `smoke/SvgEditorSmoke.cpp` (470 lines) out of [../examples/svgEditor/app.cpp](../examples/svgEditor/app.cpp), slimming `app.cpp` from 1,028 lines / 51 includes to **286 lines / 37 includes**, and moved the 4 pure raster trace regression checks (`unclassified square`, `hue merge`, `nested accents`, `bone + lock`) into `packs/rigTrace/tools/trace_smoke.cpp` per Commandment 7. Verified `example-svgEditor --smoke` (exit 0) and all 4 migrated checks in `trace_smoke`.

### 3.3 `example-kicadSch` document monolith (defer until active work)

- [ ] **Defer** splitting [../examples/example-kicadSch/SchDoc.cpp](../examples/example-kicadSch/SchDoc.cpp) (3,097 lines; `SchDoc.h` is already a 90-line pimpl with zero host-wide rebuild impact, and `app.cpp` is 298 lines).
- **How when actively working on it:** do not churn it into 8 tiny files while it remains a standalone non-ECS prototype. Either split into 3 to 4 coarse units (`SchSexpr.cpp`, `SchKiCadLib.cpp`, `SchRender.cpp`, `SchDoc.cpp`) if it stays an example, or design `rigKicadComponent` PODs + a `rigKicadSch` pack per Commandments 1 and 8 if schematic editing becomes a shared capability.

## Phase 4: Optional domain pack God files

Execute one pack repo per PR, ordered by rebuild and maintenance pain:

- [x] **`rigPixelFx`:** split `packs/rigPixelFx/src/PixelEffectSettings.h` (1,558 -> 15-line umbrella) into `src/settings/Settings{Generate,Image,Draw,Codex}.h` (narrowing 26 of 27 internal consumers), and replaced the 4 parallel giant switches in `packs/rigPixelFx/src/PixelEffectOptions.cpp` (4,527 -> 485 lines) with `EffectOptionsRegistry` across `OptionsGenerate.cpp` (1,369), `OptionsImage.cpp` (1,574), `OptionsDraw.cpp` (825), `OptionsCodex.cpp` (244), and `PixelEffectLegacyMigrate.cpp` (153). Verified with `example-pixelEditor --smoke` (106 effects).
- [x] **`rigPlotter` (`VectorDoc`):** slimmed `packs/rigPlotter/src/VectorDoc.h` from 32 to **9 `#include`s** (25 of 26 component/plot headers replaced with forward declarations + `VectorDocTypes.h`) and split `packs/rigPlotter/src/VectorDoc.cpp` (2,426 lines / 78 includes -> **244 lines / 18 includes**) across `VectorDocLayers.cpp` (487), `VectorDocAssets.cpp` (374), `VectorDocRasters.cpp` (604), `VectorDocProjectIo.cpp` (515), `VectorDocRebind.cpp` (319), and `VectorDocInternal.h` (43), fixing missing explicit includes across `rigPlotter`, `rigPlotterUi`, `rigVectorUi`, `rigDxf`, and `svgEditor`. Verified with `example-plot`, `plot_unit_smokes`, `stamp_smoke`, and `example-plotui`.
- [x] **`rigPdfWrite`:** split `packs/rigPdfWrite/src/PdfEmit.cpp` (2,459 lines / 53 includes -> **546 lines / 24 includes**) into `PdfEmitPreflight.cpp` (344; verified zero `PDFWriter`/`VarFont`/FreeType transitive includes via `ninja -t deps`), `PdfEmitPrimitives.cpp` (949), `PdfEmitText.cpp` (432; isolates `RIGKIT_HAS_VARFONT`), `PdfEmitMarks.cpp` (195), and `PdfEmitInternal.h` (157), replacing 8 `thread_local` export globals with stack-local `PdfEmitState`. Verified with `example-pdf --smoke-pdf`.
- [x] **`rigDxf`:** split `packs/rigDxf/src/DxfLoader.cpp` (3,544 lines / 23 includes -> **51 lines / 2 includes**) across `DxfEntityGeom.cpp` (951), `DxfAdapter.cpp` (881), `DxfWriter.cpp` (816), `DxfDocumentOps.cpp` (562), `DxfPathPromote.cpp` (365), and `DxfInternal.h` (107), isolating all `dxflib` (`dl_*.h`) headers exclusively to `DxfAdapter.cpp` and `DxfWriter.cpp`. Verified with `dxf_smoke` and `dxf_inspect`.
- [x] **`rigLayout`:** split `packs/rigLayout/src/LayoutCompose.cpp` (3,825 lines / 32 includes -> **287 lines / 14 includes**) along pipeline stages (`LayoutComposeStyles.cpp` 650, `LayoutComposeMasters.cpp` 586, `LayoutComposeWrap.cpp` 1,230 isolating `<regex>`, `LayoutComposePlace.cpp` 1,002, and `LayoutComposeInternal.h` 310). Verified with `example-layout --smoke-layout`. Follow-up on `LayoutCover.cpp` (1,672) and `LayoutOps.cpp` (1,600) deferred until active work.
- [x] **`rigPlotProcessors`:** replaced the 23-branch `if/else if (id == ...)` dispatch in `packs/rigPlotProcessors/src/PipelineRunner.cpp` (2,032 lines / 14 includes -> **166 lines / 5 includes**) with a static `ProcessorTable` (`id -> ProcessorEntry`) populated from processor-family TUs (`PipelineProcessorsGeom.cpp` 1,019, `PipelineProcessorsWave.cpp` 458, `PipelineProcessorsDash.cpp` 282) plus narrow internal `PipelinePathUtil.h` (60) and `PipelinePathUtil.cpp` (181). Verified with `example-plot` and `pipeline_smoke`.
- [x] **`rigNodeEditor`:** removed Commandment 6 file-scope `Metrics g_m;` (now per-frame stack-local `NodeEditorMetrics` in `NodeEditorInternal.h` + per-instance `m_nodeWidth` on `NodeEditorWindow`) and split `packs/rigNodeEditor/src/NodeEditorWindow.cpp` from 1,635 lines / 30 includes down to **344 lines / 17 includes** across `NodeEditorCanvas.cpp` (891 lines) and `NodeEditorMenus.cpp` (393 lines). Verified with `example-nodes`, `node_smoke`, and `orbit_nav_smoke`.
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

