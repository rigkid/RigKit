# Plan: Unified 2D Canvas Chrome, `rigPlotComponent` Cleanup, and Retiring `rigArtboards`

Consolidate duplicated 2D editor chrome across RigKit product hosts (**PaintPlotter**, **PixelPlotter**, **Relay**, **svgEditor**, **ufomat**, **ViewportWindow**) into media-agnostic primitives on **rigImGui**, decompose **rigPlotComponent** back into a true data-only plotter pack (eliminating the split between "plotter 2D" and "core RigWorks 2D"), fold vector-only editing helpers into **rigVectorEditor** / **rigPlotter** / **rigVectorUi**, and retire **rigArtboards** and **`VectorArtboardOverlay`**.

## Why RigKit kept reinventing 2D wheels

Two structural leaks caused parallel implementations across apps:

1. **Chrome lived inside a vector-only pack (`rigArtboards`)** that hard-depended on `rigPlotComponent` + `rigPlotter` + `rigVectorEditor`. Apps that do not load `rigPlotter` (**Relay**, **PixelPlotter**) could not use it and re-implemented rulers, guides, pan/zoom canvases, gizmos, and Bezier path overlays privately.
2. **`rigPlotComponent` grew into a 106-file / ~15.8k LOC gravity well** claiming to be "data-only" while holding generic `CPath` geometry math, portable RigWorks gradients, duplicate copies of `rigComponent`/`rigProjectComponent` PODs, transient editor state, CNC motion-planning algorithms, filesystem preset I/O, `.rig` serializers, and 4 runtime plugin registries. Non-plotter apps (`ufomat`, `svgEditor`, `rigSvg`, `rigDxf`, `rigCompositor`, `rigTrace`, `rigVectorEditor`) were forced to pull CNC bed/brush/stamp/knife code, while **Relay** avoided it and ended up on a separate 2D stack.

## Target layers

| Layer | Owner | Dependencies | Scope |
|-------|-------|--------------|-------|
| **Core data + spatial frame + pure path math** | **rigComponent** (`CSpatialFrame`, `CAnchor`, `CGuide`, `CPath`, `CPath3d`, `CGradient`, `CPaintLibrary`, `CLayer`, `CText`, `CRenderBlend`, `CPaintMask`, `CPaintClip`, `CTransform`, `CSelection`, `PathFlatten`, `PathBounds`, `PathArcs`) + **rigProjectComponent** (`CProject`, `CPage`, `FaceInsets`) + host `View2D` | Core only (zero ImGui, zero filesystem/preset I/O, zero `rigProject` serializer link) | Portable RigWorks PODs and small pure geometry helpers over `CPath`. Axis orientation and content length unit come from `rig.spatial.frame` (`CSpatialFrame`), never duplicate UI `yUp` / `flipY` / unit flags. |
| **Media-agnostic 2D chrome** | **rigImGui** | `rigkit`, `rigComponent`, Dear ImGui (zero plotter / vector-bag / pixel / layout deps) | `Rulers.{h,cpp}` (Rulers and Guides), `Canvas2D.{h,cpp}` (pan/zoom/fit, grid, artboard/page frame, marquee, tool cursor badge), `Gizmo2D.{h,cpp}` (8-handle + rotate stem + numeric X/Y/W/H/Rotate), `PathChrome.{h,cpp}` (Bezier anchors + pen preview over `ecs::CPath`), plus existing `EntityPick`, `StackListChrome`, `LayerEyeLock`, `DualColorSlots`. |
| **Plotter / CNC data pack** | **rigPlotComponent** (shrunk to true PODs) | `rigComponent`, `rigProjectComponent` (drop hard dep on `rigProject`) | Plotter/CNC PODs only: `CBed`, `CDocToMachine`, `CArtboardFixture`, `CToolSettings`, `CBrush`, `CKnife`, `CStamp`, `CStampPreview`, `CSnippet`, `CToolPaint`, `CToolpathStats`, `CToolpath3DPreview`, `CFinderSettings`, `CFillLibrary`, `CFillCache`, `CPlotPipeline`, `CLayerEffects`, `CWorkingRaster`, `CGridSettings`, `CBorderSettings`, `CCropmarkSettings`, `CSourcePlacement`, plus bag/session PODs (`CPaths`, `CVectorDoc`, `CArtboard`, `CPlotLayer`, `CTexts`, `CImages`) until converged or split into a vector-bag data pack. |
| **Domain code and UI packs** | **rigVectorEditor**, **rigPlotter**, **rigVectorUi**, **rigPlotterUi**, **rigPixelPlotterUi**, **Relay** | Domain-specific only | Pure vector editing + `PathFitOps` + `PathTools` + `SelectionBounds` + `CPathEditSelection` (`rigVectorEditor`); `VectorDoc` session, `PlotSerializers`, `Workzone`, `DocPlacement`, `PreparedBags`, `Tool*Motion`/`ToolStrokeProfile`/`StampFootprint`, preset file I/O, and format/pipeline/emit/stamp registries (`rigPlotter`); `VectorDoc` panels (`AlignPanel`, `PathfinderPanel` in `rigVectorUi`); CNC/workzone panels (`rigPlotterUi`); pixel brushes/masks/filters (`rigPixelPlotterUi`); spreads/typography/PDF (`Relay`). |

## Coordinate frame rule (`rig.spatial.frame`)

Every spatial 2D document root declares `ecs::CSpatialFrame` (`rig.spatial.frame`):

- **Screen / SVG / IDML / Relay / PixelPlotter**: `CSpatialFrame::native2D("px" | "in" | "mm")` (`space = 2d`, `right = +x`, `up = -y`, Y-down).
- **PDF / 2D CAD / UFO fonts (`ufomat`)**: `CSpatialFrame::pdf2D("mm" | "upm")` (`space = 2d`, `right = +x`, `up = +y`, Y-up).
- **CNC plotter bed (`VectorDoc`)**: `space = 3d`, `unit = "mm"`, `up = +z`, `forward = +y`, `handedness = right` (XY plan view has `+Y` screen-up).

`CSpatialFrame` exposes pure axis queries (`screenYUp()`, `unit`). `Rulers`, `Canvas2D`, `Gizmo2D`, `View2D`, and SVG/DXF import/export codecs read `CSpatialFrame` directly instead of maintaining parallel `yUp` / `flipY` / `svgFlipY` / `dxfFlipY` / `contentUnit` mirrors. Origin corners stay on `CAnchor` (`rig.spatial.anchor`).

## Audit and disposition of `rigPlotComponent`

### A. Duplicate PODs to delete (already exist on the shared floor)

| Current in `rigPlotComponent` | Shared owner | Action |
|-------------------------------|--------------|--------|
| `OriginAnchor.h` (156 LOC: 9 face cells + 3 Z heights + wire IDs + `anchorOffsetMm`) | `rigComponent/src/CAnchor.h` (`rig.spatial.anchor`, identical cells/IDs/math) | Add any missing axis-sign helpers to `CAnchor.h`, switch `CArtboard` / `CVectorDoc` / `Workzone` / `BedPresets` to `CAnchor`, delete `OriginAnchor.h`. |
| `DocEdgeInsets.h` (`BoxInsets` / `DocEdgeInsets`) | `rigProjectComponent/src/FaceInsets.h` (`FaceInsets`, identical 6 channels) | Replace `BoxInsets` / `DocEdgeInsets` with `project::FaceInsets`, delete `DocEdgeInsets.h`. |
| `CBedView` (`yUp`, `scalePxPerMm`, `originPx`, `showRulers`, `showGuides`, `showMargins`, `showBleed`, `showSlug`) | `CSpatialFrame` (`rigComponent`) + `View2D` (`rigCore`) + `rigImGui` `Canvas2D` | Drop `CBedView::yUp` (read `CSpatialFrame`); shrink `CBedView` to plotter-only preview toggles (`showTravels`, `showToolpath`, `showFinders`, `showStamps`, `showPaint`, `coordSpace`, `rulerWorkzoneId`) and retire `CBedView` usage from non-plotter apps (`ufomat`, `svgEditor`). |
| `LengthUnit.h` (`Millimetre`, `Centimetre`, `Inch`, `Point`) | `CSpatialFrame::unit` + one shared length-unit conversion helper | Unify unit strings/conversions in `rigComponent` (aligned with `CSpatialFrame::kUnits` and `rigImGui::RulerUnit`), delete `LengthUnit.h`. |
| `CPlotLayer` (`index`, `visible`, `locked`, `color`, `name`) | `rigComponent/src/CLayer.h` (`rig.spatial.layer`) + `CName` | Long-term: attach `CLayer` + `CName` to layer entities and keep only plotter-specific fields (`toolPreset`, `generator`, `padZoneId`, `pauseBefore`) on `CPlotLayer`. |
| `CCompositePass` (blend + mask) | `rigComponent/src/CRenderBlend.h` + `CPaintMask.h` (`rig.paint.mask`) + `CPaintClip.h` | Evaluate moving FBO pass metadata to `rigComponent` / `rigCompositor` so `rigCompositor` no longer hard-depends on `rigPlotComponent`. |
| `CTexts` / `CImages` vs `CText` / `CAssetRef` + `CImageFit` | `rigComponent` (`CText`, `CTextPath`, `CAssetRef`, `CImageFit`) | Document bag boundary clearly; avoid growing new fields on `CTexts`/`CImages` that diverge from `rig.media.text` / `rig.media.asset_ref`. |

### B. Generic 2D vector data and pure `CPath` math to promote to `rigComponent`

| Current in `rigPlotComponent` | Target home | Why |
|-------------------------------|-------------|-----|
| `PathFlatten.{h,cpp}` (480 LOC), `PathBounds.{h,cpp}` (196 LOC), `PathArcs.{h,cpp}` (460 LOC), `Envelope.h` | `rigComponent/src/` (beside `CPath.h` and `PathEllipticArc.{h,cpp}`) | Pure math over `ecs::CPath` with zero plotter concepts. Removes `rigPlotComponent` dependency from `ufomat` and lets Relay / PixelPlotter / SVG / font tools share one path flattener and bounds calculator. (Keep `CPaths` bag wrappers either in `rigPlotComponent` or as thin templates.) |
| `CGradient.h` (`rig.paint.gradient`), `CPaintLibrary.h` (`rig.paint.library`) | `rigComponent/src/` (+ `.rig` codec in `rigSystems`) | Already listed as portable RigWorks contracts in `docs/contract/port-map.md`. Trapping them in `rigPlotComponent` blocks Relay and PixelPlotter from using portable gradients. |

### C. Code, disk I/O, serializers, and editor state to move OUT of `rigPlotComponent`

| Current in `rigPlotComponent` | LOC (`.cpp`) | Target code pack | Why |
|-------------------------------|--------------|------------------|-----|
| `ToolLeadMotion.cpp`, `ToolStrokeProfile.cpp`, `ToolLagMotion.cpp`, `ToolStampPressure.cpp`, `ToolEmitFingerprint.cpp`, `StampFootprint.cpp` | ~2,100 | **rigPlotter** (or **rigGCode** for emit-only math) | CNC / brush / stamp trajectory physics is domain code, not component data. |
| `Workzone.cpp`, `DocPlacement.cpp`, `PreparedBags.cpp`, `PathImportMode.cpp`, `PlotPathUtil.cpp`, `DocRevision.cpp` | ~1,560 | **rigPlotter** | ECS mutation / document orchestration / bag preparation belongs in the document engine pack. |
| `BedPresets.cpp`, `FinderSettingsIo.cpp`, `ToolSettingsIo.cpp`, `FillPresets.cpp`, `ToolPresets.cpp`, `FinderPresets.cpp`, `StampPresets.cpp`, `FillStyleIo.cpp`, `PlotterPresets.cpp` | ~2,090 | **rigPlotter** | Filesystem + `AppPaths` JSON preset I/O violates `*Component` data-only rules. |
| `PlotSerializers.cpp` | 1,689 | **rigPlotter** | Removes the hard `rigProject` dependency from `rigPlotComponent` and eliminates the "named exception" in `docs/packs_using.md` (verify consumer list first per `packs_using.md`: any app loading `rigPlotComponent` for `.rig` IO without `rigPlotter` is updated). |
| `PlotFormatRegistry`, `PlotPipelineRegistry`, `PlotEmitRegistry`, `StampRegistry` | ~210 | **rigPlotter** (thin registry header if leaf packs need it without full `VectorDoc`) | Runtime plugin dispatch tables are code-pack seams, not POD data. |
| `PathFitOps.{h,cpp}` | 857 | **rigVectorEditor** | Curve fitting is vector editing code. |
| `CPathEditSelection.h` | header | **rigVectorEditor** | Transient editor tool state (including `Brush`, `Wand`, `Spiral`, and rubber-band preview coordinates), not persisted document data. |
| `CImportOptions.h` | header | Leaf codecs / `rigPlotter` session | Hardcodes `svg*` / `dxf*` / `gcode*` flags and `svgFlipY` / `dxfFlipY` workarounds inside the data trunk; derive Y-flip from `CSpatialFrame`. |
| `CPaths` CNC execution arrays (`pathZOffsets`, `pathTravel`, `pathNoPickup`, `pathStampStep`, `pathLiteral`, `pathNoFlip`, `pathFilletOutMm/InMm`) | header | Separate sibling component (e.g. `CPlotPathMeta`) or keep clearly partitioned | Lets generic 2D vector users (`rigSvg`, `rigDxf`, `svgEditor`, `rigVectorEditor`) touch vector styling without CNC/brush/stamp execution arrays. |

## Disposition of `rigArtboards`

| Current file | Symbols | Target home |
|--------------|---------|-------------|
| `SurfaceChrome.{h,cpp}` (guides) | `drawGuides`, `pickGuide` | `rigImGui/src/Rulers.{h,cpp}` |
| `SurfaceChrome.{h,cpp}` (canvas) | `drawMarquee`, `applyToolCursor` | `rigImGui/src/Canvas2D.{h,cpp}` |
| `SurfaceChrome.{h,cpp}` (path) | `PathChromeStyle`, `pathChromeHitMm`, `drawPathAnchors`, `drawPenPreview`, `drawPenRubberBand` | `rigImGui/src/PathChrome.{h,cpp}` (over `rigComponent::CPath`) |
| `SurfaceView.{h,cpp}` | `SurfaceView` (pan, zoom-under-cursor, fit, `drawGrid`, `drawArtboards`) | `rigImGui/src/Canvas2D.{h,cpp}` (reading `CSpatialFrame`) |
| `SurfaceGizmo.{h,cpp}`, `SurfaceXform.h`, `SurfaceNumeric.{h,cpp}` | 8-handle + rotate gizmo, transient xform, numeric fields | `rigImGui/src/Gizmo2D.{h,cpp}` (replaces `Handle2D.{h,cpp}`) |
| `PathTools.{h,cpp}` | `segmentHitT`, `pickHitAcrossLayers`, `marqueeHits*`, `penClickAction`, `penCommitPreview`, `make*Path` | `rigVectorEditor/src/PathTools.{h,cpp}` (zero ImGui) |
| `SelectionBounds.{h,cpp}` | `SelBounds`, `selectionBoundsOfBag`, `selectionBounds` | `rigVectorEditor/src/SelectionBounds.{h,cpp}` (+ `VectorDoc` helper in `rigPlotter`) |
| `AlignPanel.{h,cpp}`, `PathfinderPanel.{h,cpp}` | `AlignPanel`, `PathfinderPanel` | `rigVectorUi/src/` (`rigPlotterUi` links `rigVectorUi` without double-registering its shell) |
| `SurfaceSeam.h` | `SurfaceMap`, `SurfaceApply`, `SurfacePickable`, `SurfaceSeam` | Deleted (replaced by `CanvasMap2D` + `Gizmo2D` callback) |

## Disposition of `VectorArtboardOverlay` (and `PlotterMainView` deduplication)

`packs/rigVectorUi/src/VectorArtboardOverlay.{h,cpp}` (~2,675 LOC, one 1,150-line `drawAndEdit()`, 55+ members) grew into a God-class welding 6 distinct subsystems into a single legacy `ImGuiPanel` (`Document###vector.artboard`) that already fights `VectorDocTabWindow` (`m_hostedByTabs` shim). Furthermore, `packs/rigPlotterUi/src/PlotterMainView.cpp` (~2,950 LOC) duplicates its selection commands (`canDeleteSelection`/`deleteSelection`, `canFitSelection`/`fitSelectionCurves`), Pen/DirectSelect/Shape tool loops, and gizmo bridge.

Once Phases 1–5 complete, **`VectorArtboardOverlay` is no longer needed and is deleted**. Every line moves either to shared **rigImGui** chrome, pure **rigVectorEditor** / **rigVectorUi** helpers, or `VectorDocTabWindow` (`###doc.<id>` per `docs/contract/ui.md`):

| Current in `VectorArtboardOverlay` | LOC | Target home | Notes / defects fixed |
|------------------------------------|-----|-------------|-----------------------|
| Legacy `ImGuiPanel` + `m_hostedByTabs` shim (`Document###vector.artboard`, `m_dockInCentral`, dual `m_commands->poll()`) | ~160 | **Deleted** (`VectorDocTabWindow` using `panel::kDocIdPrefix` `###doc.<id>` is the sole document window; `rigVectorUi` polls `m_commands` directly) | Eliminates tab-vs-single-panel split and `###vector.doc.` non-standard prefix. |
| Rulers + Guides | ~100 | `rigImGui/src/Rulers.{h,cpp}` (**done in Phase 1**) | ~20 LOC adapter left in document view. |
| Pan / zoom / fit / `CViewFrame` / sheet + margins + bleed + slug / marquee / tool cursor | ~220 | `rigImGui/src/Canvas2D.{h,cpp}` (Phase 3) | Drops `m_doc->bedView()` and `view.yUp = false` hacks from `rigVectorUi`. |
| Bezier anchors / handles / pen preview / rubber band | ~90 | `rigImGui/src/PathChrome.{h,cpp}` (Phase 3) | Shared with `PlotterMainView`, `ufomat`, and `Relay`. |
| 8-handle + rotate gizmo + live text/image xform | ~280 | `rigImGui/src/Gizmo2D.{h,cpp}` (Phase 4) | `BoxXform2D` deletes both copy-pasted 20-line 8-handle origin switches (`applyLiveTextXform` / `applyLiveImageXform`). |
| Stateless document edit commands (`deleteSelection`, `reorderSelection`, `fitSelectionCurves`, `duplicateSelectionForDrag`, Offset Path preview/commit, cross-layer text/image pick, unified selection bounds) | ~480 | `rigVectorUi/src/VectorSelectionOps.{h,cpp}` (zero ImGui; pure path ops shared with `PlotterMainView` via `rigVectorEditor`) | Decouples `rigVectorUi::registerEditMenu()` from any viewport panel and removes duplicate delete/fit code from `PlotterMainView`. |
| Vector art renderer (fills, strokes w/ cap/join/dash, outline mode, masked `Compositor` FBO layers, shaped text, placed images) | ~300 | CODE-pack SUDE `VectorSceneRenderer` (`rigPlotter` + `rigVectorEditor/src/VectorMeshCache.{h,cpp}` + `rigCompositor`, zero ImGui; see `docs/plan_sude_vector_render.md`) | Adds content-hash mesh/FBO cache and works in Show mode; `*Ui` presents the texture via `ImGui::Image` and draws editor chrome only. |
| Interactive tool controller (PenDraw/Add/Remove, DirectSelect, ObjectSelect, Rect/Ellipse/Spiral, Marquee, Alt-duplicate, shortcuts) | ~480 | `rigVectorUi/src/VectorCanvasTools.{h,cpp}` (over `Canvas2D` + `PathChrome` + `Gizmo2D`, Phase 4–5) | Consumed by both `VectorDocTabWindow` and `PlotterMainView`, deleting ~600 LOC of duplicated Pen/Shape/DirectSelect/ObjectSelect loops from `PlotterMainView.cpp`. |
| Inline text shaping cache + UTF-8 keyboard editor (`TextCacheEntry`, caret blink) | ~210 | `rigVectorUi/src/VectorTextEditor.{h,cpp}` | Clears shaping cache on session switch (fixes `(layerIndex, textIndex)` cross-tab collisions). |
| Placed-image texture/pixel cache + raster Brush tool (`ImageCacheEntry`, `<stem>-paint.png`, `PixelPatch` undo) | ~300 | `rigVectorUi/src/VectorImageBrush.{h,cpp}` (long-term: delegate raster editing to `rigPixelPlotter` when linked, e.g. `example-studio`) | Releases GL textures on session close; avoids raw `VectorArtboardOverlay* this` captures inside `UndoStack` lambdas. |
| Dead `m_status` (written 31x, never read) | ~55 | Route status messages to `Mui::statusBar()` | Surfaces user feedback (`"Convert to outlines to rotate text"`, `"Brush: click a placed image"`, etc.). |

## Execution phases

### Phase 1 - Unified Rulers and Guides in `rigImGui` (done)

1. Add pure `screenYUp()` helper on `ecs::CSpatialFrame` in **rigComponent**.
2. Upgrade `rigImGui/src/Rulers.{h,cpp}` into **Rulers and Guides**:
   - Honors `UiPrefs` (`rulerUnit`, `rulerThickness`, `rulerMinorTicks`, `rulerMajorPx`), rounds major ticks in display units, draws minor ticks, gold `0`, optional origin crosshair, cursor ticks, and RMB unit popup (with optional app submenu hook).
   - Full `CGuide` lifecycle: top ruler to horizontal guide, left ruler to vertical guide (Illustrator / InDesign standard), chrome-pass full-canvas drawing, screen-space hit testing (`uiPx(6)`), live drag preview, drop-back-on-ruler discard/delete with badge, `Esc` cancel restoring `beforePos`, `clearGuides`.
   - Keep `Rulers.h` narrow (forward-declare `MEcs` / `UiPrefs` / `CSpatialFrame`; include `CGuide.h` and `MEcs.h` only in `Rulers.cpp`).
3. Remove `artboards::drawGuides` and `artboards::pickGuide` from `rigArtboards/src/SurfaceChrome.{h,cpp}`.
4. Migrate **Relay** (spreads + master edit, drop `##RelayoutRulerHit` and private guide code), **PaintPlotter** (`rigPlotterUi`), **rigVectorUi**, **PixelPlotter** (`rigPixelPlotterUi`), **ViewportWindow**, **Mui**, and **ufomat**. Stamp `CSpatialFrame` on document roots that do not yet emit it.
5. Add the Shared Chrome Inventory to `packs/rigImGui/README.md` (linked from `AGENTS.md`), add a thin `Relay/AGENTS.md`, and add a `tools/check-invariants.sh` guard flagging private `CGuide` / ruler drawers outside `rigImGui`.

### Phase 2 - `rigPlotComponent` floor deduplication (zero-behavior-change wins)

1. Delete `OriginAnchor.h` in `rigPlotComponent` and switch all callers to `rigComponent/src/CAnchor.h`.
2. Delete `DocEdgeInsets.h` in `rigPlotComponent` and switch all callers to `rigProjectComponent/src/FaceInsets.h`.
3. Move pure `CPath` math (`PathFlatten`, `PathBounds`, `PathArcs`, `Envelope`) into **rigComponent** (leaving thin `CPaths` bag helpers in `rigPlotComponent`).
4. Move portable RigWorks `CGradient` and `CPaintLibrary` into **rigComponent** (with `.rig` codecs in **rigSystems**).
5. Unify `LengthUnit.h` with `CSpatialFrame::unit` / `rigImGui` unit conversions and remove `LengthUnit.h`.
6. Drop `rigPlotComponent` from **`examples/ufomat`** (once `Canvas2D` replaces `CBedView` in Phase 3).

### Phase 2b - Carve pure subsystems out of `VectorArtboardOverlay` (parallel-safe prep inside `rigVectorUi`)

Touches only `packs/rigVectorUi/` (zero overlap with Phase 2 in `rigPlotComponent` or Phase 3 in `rigImGui`) and avoids any throwaway work:

1. Extract `VectorSelectionOps.{h,cpp}` (zero ImGui): `canDeleteSelection`/`deleteSelection`, `canFitSelection`/`fitSelectionCurves`, `canReorderSelection`/`reorderSelection`, `duplicateSelectionForDrag`, `refreshOffsetPreview`/`commitOffsetPath`, `pickTextAcrossLayers`, `pickImageAcrossLayers`, and unified selection bounds. Wire `rigVectorUi::registerEditMenu()` directly to `VectorSelectionOps`.
2. Extract `VectorTextEditor.{h,cpp}`: `TextCacheEntry` shaping cache (cleared on session switch), UTF-8 caret/keyboard handling, and caret measurement.
3. Extract `VectorImageBrush.{h,cpp}`: `ImageCacheEntry` GL texture + lazy `Raster` store (pruned on session close), `<stem>-paint.png` save, and `PixelPatch` undo without capturing a panel `this` pointer.
4. Route status messages to `Mui::statusBar()` and delete dead `VectorArtboardOverlay::m_status`.
5. Deduplicate the copy-pasted 8-handle anchor switch between `applyLiveTextXform` and `applyLiveImageXform` into one local helper (deleted entirely once `Gizmo2D` lands in Phase 4).

### Phase 3 - Universal 2D Canvas and Path Chrome in `rigImGui`

1. Add `rigImGui/src/Canvas2D.{h,cpp}` (`CanvasMap2D` reading `CSpatialFrame`, pan/zoom-under-cursor/fit, grid, frame/page/margin/bleed/slug rect, marquee, generic `applyToolCursor`).
2. Add `rigImGui/src/PathChrome.{h,cpp}` (Bezier anchors + pen preview over `ecs::CPath`).
3. Retire `CBedView::yUp` (derive from `CSpatialFrame`) and remove `CBedView` from non-plotter apps (`ufomat`, `svgEditor`).
4. Move vector scene rendering and tessellation caching into UI-free CODE packs (`rigVectorEditor/src/VectorMeshCache.{h,cpp}` + `rigCompositor/src/VectorSceneRenderer.{h,cpp}`) so `*Ui` presents an FBO texture + chrome only (see `docs/plan_sude_vector_render.md`).
5. Migrate `rigPlotterUi`, `rigVectorUi`, `ufomat`, `PixelPlotter` (drop hand-rolled `m_viewZoom/Pan`), and `Relay` (`path_frame_tools.cpp`).

### Phase 4 - Universal 2D Transform Gizmo in `rigImGui`

1. Add `rigImGui/src/Gizmo2D.{h,cpp}` (8-handle + rotate stem + numeric fields emitting plain `BoxXform2D`).
2. Wrap or retire `Handle2D.{h,cpp}`.
3. Extract `rigVectorUi/src/VectorCanvasTools.{h,cpp}` over `Canvas2D` + `PathChrome` + `Gizmo2D` (killing the legacy handle-origin math in `applyLiveTextXform` / `applyLiveImageXform`).
4. Migrate `rigPlotterUi` (reusing `VectorCanvasTools` + `VectorSelectionOps` to delete ~600 LOC of duplicated Pen/Shape/DirectSelect/Delete/Fit loops from `PlotterMainView`), `rigVectorUi`, `Relay` (replace `frameHandlePoints`), and `PixelPlotter` (replace `m_xformDrag` / `m_cropDrag`).

### Phase 5 - Fold vector math/panels, retire `VectorArtboardOverlay`, and retire `rigArtboards`

1. Move `PathTools.{h,cpp}`, `SelectionBounds.{h,cpp}`, `PathFitOps.{h,cpp}`, and `CPathEditSelection.h` into **rigVectorEditor** (plus `surface_smoke` coverage).
2. Move `AlignPanel.{h,cpp}` and `PathfinderPanel.{h,cpp}` into **rigVectorUi** and consume from **rigPlotterUi**.
3. Retire `VectorArtboardOverlay.{h,cpp}` completely: `VectorDocTabWindow` (`panel::kDocIdPrefix` `###doc.<id>`) composes `Canvas2D` + `VectorSceneRenderer` + `VectorCanvasTools` + `VectorTextEditor` + `VectorImageBrush` + `Rulers` directly, and `rigVectorUi` polls `m_commands` without a hidden legacy panel. Update `examples/svgEditor/app.cpp` to drop `vectorUi->artboard()`.
4. Remove `rigArtboards` from all `app.json` / `pack.json` / `CMakeLists.txt` manifests (`PaintPlotter`, `svgEditor`, `example-studio`, `ufomat`, `example-dxf`, `rigPlotterUi`, `rigVectorUi`), `docs/packs_catalog.md`, and `docs/api/pack-remotes.txt`.

### Phase 6 - Extract code, disk I/O, and serializers out of `rigPlotComponent`

1. Move motion/brush/stamp algorithms (`ToolLeadMotion`, `ToolStrokeProfile`, `ToolLagMotion`, `ToolStampPressure`, `ToolEmitFingerprint`, `StampFootprint`), `Workzone`, `DocPlacement`, `PreparedBags`, `PathImportMode`, `PlotPathUtil`, and `DocRevision` into **rigPlotter** (keeping leaf packs decoupled via thin headers/seams where needed).
2. Move all filesystem preset I/O (`BedPresets`, `ToolPresets`, `StampPresets`, `FinderPresets`, `FillPresets`, `*SettingsIo`, `PlotterPresets`) into **rigPlotter**.
3. Audit every consumer of `rigPlotComponent` without `rigPlotter` (`svgEditor`, `example-studio`, `rigSvg`, `rigDxf`, `rigGCode`, `rigCompositor`, `rigTrace`, `rigVectorEditor`); move `PlotSerializers.cpp` to **rigPlotter** (or split generic vector codecs cleanly) so `rigPlotComponent` drops its hard dependency on `rigProject`.
4. Replace `CImportOptions::svgFlipY` / `dxfFlipY` with `CSpatialFrame::screenYUp()` inside `rigSvg` and `rigDxf`.
5. Add a `tools/check-invariants.sh` check banning `<filesystem>` / `<fstream>` / `AppPaths` inside any `*Component` data pack so no data pack can silently accumulate disk I/O again.

## Constraints and risks

- **Pi floor**: Pure `ImDrawList` lines/rects/text, zero per-frame heap allocations on hot draw paths, GLES-safe.
- **Rebuild cost**: Keep `Rulers.h`, `Canvas2D.h`, `Gizmo2D.h`, and `PathChrome.h` separate and narrow; never widen `Mui.h` with ECS or component headers.
- **Consumer safety during Phase 6**: Before moving `PlotSerializers.cpp` or registries out of `rigPlotComponent`, verify every pack in the dependency graph (`rigSvg`, `rigDxf`, `rigGCode`, `rigCompositor`, `rigPlotFinders`, `rigPlotProcessors`, `rigPlotGenerators`, `rigPlotStamp`, `rigPainty`, `rigTrace`, `rigVectorEditor`, `svgEditor`, `example-studio`) so standalone builds and CI (`paths_smoke`) stay green at every commit.
- **Submodules**: Commit `rigComponent` and `rigImGui` inside their submodules before bumping pointers in `RigKit`.
