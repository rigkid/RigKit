# God-file audit and refactor plan

Living plan for splitting true God files, eliminating single-TU rebuild bottlenecks, and closing `*Ui` pack boundary leaks across the RigKit host, core submodule packs, host examples, and in-org optional packs.

Related rules: [commandments.md](contract/commandments.md), [seams.md](contract/seams.md), [ui.md](contract/ui.md), [pi-host.md](contract/pi-host.md), [packs_using.md](packs_using.md), [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md).

## Triage criteria

From a full scan of 2,333 first-party source files (excluding `third_party/`, `build/`, and generated trees), 72 files are 1,000+ lines and 17 are 2,000+ lines. Host `src/` is clean (no file reaches 800 lines).

Files are bucketed by RigKit architecture rather than raw line count:

- **Split (True God file, boundary violation, or rebuild bottleneck):** mixes unrelated subsystems, puts GL texture uploads or scene prep inside a `*Ui` pack, triggers `/bigobj` or wide header rebuild cascades, or buries large integration smoke harnesses inside an example app shell.
- **Defer (Moderate split candidate):** one domain that grew large; worth splitting for incremental build ergonomics when actively working in that pack.
- **Leave alone (Cohesive long file):** single clear owner with narrow include fan-out; splitting adds boilerplate without meaningful rebuild or clarity gains.

```mermaid
flowchart LR
  subgraph phase1 [Phase 1: Core Submodules]
    CS[rigSystems ComponentSerializers]
    CI[rigProject ContractImport]
    MUI[rigImGui Mui]
  end

  subgraph phase2 [Phase 2: Ui Boundary Fixes]
    PPP[rigPixelPlotterUi PixelPlotterPanel]
    PMV[rigPlotterUi PlotterMainView]
  end

  subgraph phase3 [Phase 3: Host Examples]
    KS[example-kicadSch SchDoc]
    UFO[ufomat app]
    EXS[pixelEditor and svgEditor smokes]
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

Highest host-wide leverage: every RigKit app links these packs, and both `ComponentSerializers.cpp` and `ContractImport.cpp` already require `/bigobj` / `-Wa,-mbig-obj` in CMake due to single-TU section counts (which also hurts Raspberry Pi compile time and RAM).

### 1.1 `rigSystems` serializer rebuild bottleneck

- [ ] Split `packs/rigSystems/src/ComponentSerializers.cpp` (2,888 lines; pulls in ~52 `rigComponent` headers in one TU).
- Keep `packs/rigSystems/src/ComponentSerializers.h` unchanged. Split into domain TUs wired from `ComponentSerializersRegister.cpp` via pack-private `register*Serializers(ComponentSerializerRegistry&)` helpers (no new virtual abstraction):
  - `ComponentSerializersSpatial.cpp` (transform, spatial frame, relationship, anchor, group, layer, camera, orbit, tags)
  - `ComponentSerializersGeometry.cpp` (rectangle, ellipse, line, polygon, regular polygon, star, arc, spline, spline3d, nurbs, ring, mesh, path)
  - `ComponentSerializersRender.cpp` (draw/stroke styles, light, environment, material, visibility, blend, image fit)
  - `ComponentSerializersPaint.cpp` (paint clip, mask, markers, marker, pattern, order, filter, filter step, library)
  - `ComponentSerializersUi.cpp` (ui panel, group, control, action)
  - `ComponentSerializersTextMedia.cpp` (text, text path, font face, asset ref, instance)
  - `ComponentSerializersMisc.cpp` (palette, indexed atlas, face/edge selection, guide, selectable, curve)
  - `ComponentSerializersRegister.cpp` (`registerComponentSerializers` dispatcher)
- Register the new `.cpp` files in `packs/rigSystems/CMakeLists.txt` and verify whether `/bigobj` / `-Wa,-mbig-obj` can be dropped.

### 1.2 `rigProject` importer monolith

- [ ] Split `packs/rigProject/src/ContractImport.cpp` (1,571 lines; ~40 includes; requires `/bigobj`).
- Keep `packs/rigProject/src/ContractImport.h` as the only public header. Split into:
  - `ContractImportHelpers.cpp` (`loadFile`, `styleFrom`, `applyTransform`, mesh builder, `kKnown`, render attach, `resolveEntity`)
  - `ContractImportCodecPath.cpp` (codec-registry entity loop branch and post-passes)
  - `ContractImportFloorPath.cpp` (no-codec floor attachment branch)
  - `ContractImport.cpp` (thin `importContractJsonImpl` orchestration, public overloads, `contractGet*` / `contractSet*`)
- Register the new `.cpp` files in `packs/rigProject/CMakeLists.txt`.
- Leave `packs/rigProject/src/rig/pages.h` (783 lines) header-only unless app compile times justify requiring a `rigProject` link and moving `pages_detail` bodies to `pages.cpp`.

### 1.3 `rigImGui` `Mui` class and hot header

- [ ] Slim `packs/rigImGui/src/Mui.h` (798 lines, ~75 member fields, 14 `#include "Mui.h"` TUs) and shard `packs/rigImGui/src/Mui.cpp` (2,810 lines, ~57 includes).
- Preserve `class Mui : public IMui` and its public API, following the existing `MuiWorkspaces.cpp` pattern:
  - Extract `UiPrefs`, `HostPanel`, `Notification`, and `Modal` into `packs/rigImGui/src/UiPrefs.h`.
  - Forward-declare `HostMenuBar`, `ImGuiStyleKit`, and ruler helpers in `Mui.h`; remove `#include "Mui.h"` from `packs/rigImGui/src/Handle2D.h`.
  - Extract `.cpp` shards and list them in `packs/rigImGui/CMakeLists.txt`:
    - `MuiToolRail.cpp` (`hasActiveToolRail`, `dockToolRail`, `renderToolRail`, lines 333 to 708)
    - `MuiStatusBar.cpp` (status bar and progress helpers, lines 2283 to 2808)
    - `MuiHostPanels.cpp` (`hostPanelTitle`, `ensureHostPanel`, `addHostPanel*`, `setFirstRunHostDockLayout`, `showPreferences`, lines 1347 to 1530)
    - `MuiFileBrowserPrefs.cpp` (recent files, pinned folders, browser view/hidden `MSettings` persistence, lines 1776 to 1943)

## Phase 2: `*Ui` pack boundary violations and mega-panels

These two files combine the largest TU sizes in the workspace with GPU texture uploads and raster/toolpath work living inside `*Ui` packs instead of CODE packs. Coordinate with [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md) where texture handles cross into `rigRendering`.

### 2.1 `rigPixelPlotterUi` mega-panel

- [ ] Clean up `packs/rigPixelPlotterUi/src/PixelPlotterPanel.cpp` (9,825 lines) and `PixelPlotterPanel.h` (557 lines).
- Boundary fixes (move GPU/raster work out of `*Ui` into `rigPixel` or `rigImage`):
  - Move `syncAsciiEffectFont` and module-static `g_asciiAtlasTex` (lines 488 to 528), `makeThumbTex` / `destroyGpuTex` (lines 670 to 706), and floating-selection CPU-to-GPU upload (`m_selOverlayTex`, lines 8021 to 8077) to a CODE pack (`rigPixel` or `rigImage`) exposing texture handles.
  - Remove `#include "rendering/U_gladGlfw.h"` from `PixelPlotterPanel.cpp` once GPU helpers move.
- TU splits inside `packs/rigPixelPlotterUi/src/`:
  - `PpStepSettings.cpp` — move `rigkit::pixel::drawStepSettings` (~2,928 lines, lines 3874 to 6802) next to its existing declaration in `StepSettingsUi.h`.
  - `PpFileMenu.cpp` — `registerFileMenu` and shortcut/menu wiring (lines 1790 to 2748).
  - `PpMainView.cpp` — `drawMainView`, canvas input, tool interaction, overlay display (lines 7328 to 8501).
  - `PpSession.cpp` — multi-document lifecycle, undo, project IO (lines 728 to 1788).
  - `PpDockLayout.cpp` — dock builder and dock window wrappers (lines 2772 to 2896 and 8722 to 8819).
  - `PpBrushColorChrome.cpp` — brush preview draw-list helpers and colour panel tail (lines 8821 to 9825).
  - Keep `PixelPlotterPanel.cpp` as the panel shell, `drawFeed`/`drawDocument`/`drawCanvas`, and effects stack orchestration.

### 2.2 `rigPlotterUi` bed view

- [ ] Clean up `packs/rigPlotterUi/src/PlotterMainView.cpp` (2,651 lines) and companion `PlotterToolPanel.cpp` (1,728 lines).
- Boundary fixes (move to `rigPlotter`):
  - Move `stampBag` CPU raster and GL texture upload (lines 473 to 646) to `packs/rigPlotter/src/PlotBedPaintRaster.cpp` and remove `U_gladGlfw.h` from `PlotterMainView.cpp`.
  - Move toolpath preview preparation (`gcode::preparePreviewPaths` / `plot::buildToolpath3D`, lines 1471 to 1515) into `packs/rigPlotter/src/PlotToolpathOverlay2D.cpp`.
- TU splits inside `packs/rigPlotterUi/src/`:
  - `PlotterMainViewDraw.cpp` (bed presentation stack: sheet, zones, baked path texture, overlays)
  - `PlotterMainViewInteraction.cpp` (rulers, picking, workzone drag, pen/shape tools, gizmos, lines 1575 to 2649)
  - `PlotterMainView.cpp` (panel shell, selection/undo, menus)
  - Optional follow-up: split `PlotterToolPanel.cpp` into `PlotterToolBrushUi.cpp`, `PlotterToolStampUi.cpp`, `PlotterToolLeadUi.cpp`.

## Phase 3: Host examples and misplaced pack smokes

### 3.1 `example-kicadSch` document monolith

- [ ] Split [../examples/example-kicadSch/SchDoc.cpp](../examples/example-kicadSch/SchDoc.cpp) (3,097 lines). Leave `app.cpp` (298 lines) untouched.
- Split inside `examples/example-kicadSch/` (candidate for a future `rigKicadSch` leaf pack if reused):
  - `SchSexpr.h` / `SchSexpr.cpp` (s-expr parser/printer, lines 26 to 188)
  - `SchKiCadLib.h` / `SchKiCadLib.cpp` (sym-lib-table, resolve, catalog, embed, lines 658 to 830, 888 to 963, 1186 to 1381, 1455 to 1760)
  - `SchSymbolGeom.h` / `SchSymbolGeom.cpp` (symbol geometry emission, lines 357 to 657)
  - `SchSheetModel.h` (`SchSheet`, `SheetLink`, `SchNav`)
  - `SchSheetIO.cpp` (`loadSheet`, save, indexing)
  - `SchRender.h` / `SchRender.cpp` (primitives, picker/nav overlays, schematic draw, lines 1110 to 1179, 1383 to 1453, 2902 to 3097)
  - `SchEdit.cpp` (pick/drag, place, chooser, sheet nav)
  - `SchDoc.cpp` (thin facade)

### 3.2 `ufomat` all-in-one app

- [ ] Split [../examples/ufomat/app.cpp](../examples/ufomat/app.cpp) (2,510 lines) into sibling panel TUs under `examples/ufomat/`:
  - `GlyphSurfacePanel.cpp` (lines 869 to 1553)
  - `UfomatLayersSlot.cpp` (lines 345 to 719)
  - `GlyphListPanel.cpp` (lines 172 to 338)
  - `FontInfoPanel.cpp` (lines 721 to 867)
  - `KernPanel.cpp` (lines 1795 to 1976)
  - `UfomatPreview.cpp` (`drawShapedPreview`, `drawKernMetricsTable`, `PreviewPanel`, `FeaturesPanel`)
  - `app.cpp` (thin `UfomatApp` bootstrap, UFO open/save, dock wiring)
- Verify `FontFind.h` ownership inside `packs/rigFont` per [Commandment 7](contract/commandments.md).

### 3.3 `example-pixelEditor` and `svgEditor` smoke harnesses

- [ ] Extract `PixelEditorGenImageTool.cpp`, `smoke/PixelEditorSmoke.cpp`, and `batch/PixelEditorBatch.cpp` out of [../examples/example-pixelEditor/app.cpp](../examples/example-pixelEditor/app.cpp) (1,253 lines; ~910 lines are `runSmoke` and `runBatch`). Migrate pure pack checks into `packs/rigPixel/tools/` over time.
- [ ] Extract `smoke/SvgEditorSmoke.cpp` out of [../examples/svgEditor/app.cpp](../examples/svgEditor/app.cpp) (1,030 lines; ~660 lines are `runSmoke`), and move the raster trace regression tests (lines 732 to 1022) into the existing `packs/rigTrace/tools/trace_smoke.cpp` per Commandment 7.

## Phase 4: Optional domain pack God files

Execute one pack repo per PR, ordered by rebuild and maintenance pain:

- [ ] **`rigPixelFx`:** split `packs/rigPixelFx/src/PixelEffectSettings.h` (1,558 lines; 27 direct `#include`s across the pack) into per-domain POD headers under `src/settings/`; split `packs/rigPixelFx/src/PixelEffectOptions.cpp` (4,527 lines) into effect-family codec TUs plus `PixelEffectLegacyMigrate.cpp` (lines 3265 to 3373) and `PixelEffectDriveSlots.cpp` (lines 3374 to 4515).
- [ ] **`rigLayout`:** split `packs/rigLayout/src/LayoutCompose.cpp` (3,825 lines) into `LayoutComposePlace.cpp`, `LayoutComposeWrap.cpp`, `LayoutComposeStyles.cpp`, `LayoutComposeMasters.cpp`, and thin `LayoutCompose.cpp`. Follow up on `LayoutCover.cpp` (1,672) and `LayoutOps.cpp` (1,600) by sub-domain.
- [ ] **`rigDxf`:** split `packs/rigDxf/src/DxfLoader.cpp` (3,544 lines; mixes reader, writer, promotion, and document ops) into `DxfAdapter.cpp`, `DxfEntityGeom.cpp`, `DxfPathPromote.cpp`, `DxfWriter.cpp`, `DxfDocumentOps.cpp`, and thin `DxfLoader.cpp`.
- [ ] **`rigPlotter` and `rigPdfWrite`:** split `packs/rigPlotter/src/VectorDoc.cpp` (2,426 lines) into `VectorDocLayers.cpp`, `VectorDocAssets.cpp`, `VectorDocRasters.cpp`, `VectorDocProjectIo.cpp`, and `VectorDocRebind.cpp`, and pull nested PODs out of `VectorDoc.h` (593 lines) into `VectorDocTypes.h`. Split `packs/rigPdfWrite/src/PdfEmit.cpp` (2,457 lines) into `PdfEmitPrimitives.cpp`, `PdfEmitText.cpp`, `PdfEmitMarks.cpp`, `PdfEmitPreflight.cpp`, and thin `PdfEmit.cpp`.
- [ ] **`rigPlotProcessors`:** split `packs/rigPlotProcessors/src/PipelineRunner.cpp` (2,032 lines) into processor-family TUs (`PipelineProcessorsGeom.cpp`, `PipelineProcessorsWave.cpp`, `PipelineProcessorsDash.cpp`) plus thin dispatch in `PipelineRunner.cpp`.
- [ ] **`rigNodeEditor`:** split `packs/rigNodeEditor/src/NodeEditorWindow.cpp` (1,635 lines) into `NodeEditorCanvas.cpp` (lines 851 to 1469), `NodeEditorMenus.cpp`, and thin `NodeEditorWindow.cpp`.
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

