# Plan: UI-Free SUDE Vector Rendering and `*Ui` Boundary Enforcement

Separate **scene rendering** (tessellation, FBO compositing, GL shaders, Show-mode present) from **`*Ui` editor chrome** (`ImGui::Image` viewport display, rulers, guides, path anchors, gizmos, selection highlights, text caret) across RigKit packs and product hosts.

## Architectural Rule (Commandments 4 and 9)

- **CODE packs / SUDE `Draw` systems own scene rendering.** Any geometry tessellation (`FillMesh` / `StrokeMesh`), layer compositing (`Compositor`, FBOs), GL shader/VAO pipelines, or texture baking lives in a UI-free CODE pack (`rigVectorEditor`, `rigCompositor`, `rigRender3D`, `rigPixelPlotter`, `rigPlotter`) and runs in SUDE `Draw` (or on-demand FBO bake) with zero Dear ImGui headers.
- **`*Ui` packs own chrome and viewport display only.** A `*Ui` panel displays the CODE pack's rendered texture via `ImGui::Image` (`PresentImage.h`, matching `rigRender3D` + `ViewportWindow` and `rigPixelPlotter` + `PixelPlotterPanel`) and overlays lightweight editor chrome (`Canvas2D`, `PathChrome`, `Gizmo2D`, `Rulers`, selection outlines, caret, drag previews).
- **No unguarded ImGui in CODE or `*Component` packs.** Pure engine/geometry/IO packs must compile cleanly without `rigImGui`; optional UI adapters (such as file thumbnail decoders) live behind `#ifdef <PACK>_HAS_RIGIMGUI` or in a sibling `*Ui` pack.

## Audit of Existing Violations

### A. Scene rendering, GL pipelines, FBOs, and tessellation inside `*Ui` packs

| Pack / File | Violation | Disposition |
|---|---|---|
| `rigVectorUi` (`VectorArtboardOverlay.cpp`) | Owned `compositor::Compositor`, `SolidFillDrawer`, Clipper2/earcut `fillMesh`/`strokeMesh`, and `ImDrawList::PrimReserve` inside `*Ui` | **Done (Step 1):** Moved to `pathEdit::VectorMeshCache` (`rigVectorEditor`) + `compositor::VectorSceneRenderer` (`rigCompositor`); `rigVectorUi` presents the baked FBO texture + chrome only, with zero allowlist entry in `check-invariants.sh`. |
| `rigTraceUi` (`TracePreview.{h,cpp}`) | Copy-pasted `strokeContours` + `paintMesh` (`fillMesh` / `strokeMesh` / `PrimReserve`) | **Done (Step 2):** Migrated onto `compositor::VectorSceneRenderer` (`bakeTexture` + `dl->AddImage`); **Gate B allowlist is now zero**. |
| `rigPlotterUi` (`BedPathGpuPresenter.{h,cpp}`) | Custom GLSL shader + VAO/VBO/IBO vector path renderer via `ImDrawList::AddCallback` | **Done (Step 3):** Moved to UI-free `BedPathRenderer.{h,cpp}` in `rigPlotter` (FBO `bakeTexture` + Show-mode `drawToCurrentFramebuffer`); `rigPlotterUi` displays the baked texture via `dl->AddImage` and dropped off Gate A's allowlist. |
| `rigPixelPlotterUi` (`PpModelPreview.cpp`) | 1,050-line private OpenGL 3D FBO + shader + VAO/VBO/IBO mesh renderer | **Done (Step 4):** Extracted UI-free `pixel::ModelPreviewRenderer.{h,cpp}` into `rigPixelPlotter`; `PpModelPreviewWindow` displays the FBO texture via `addImagePresent` only (**Gate A allowlist is now zero**). |
| `rigPlotterUi` (`PlotterMainView.cpp`), `rigPixelPlotterUi` (`PixelPlotterPanel.cpp`, `rigPixelPlotterUi.cpp`) | Raw `glGenTextures` / `glTexImage2D` in panels | **Done:** Routed through `rig::image::upload` / `setPixels` / `destroy` (`rigImage`); FBO color attachments (e.g. Relay `GlColorTarget`) stay raw GL in the owning CODE/render layer. |
| `Relay` (`src/ui/page_thumbs.cpp`, `src/ui/ink_preview.cpp`, `src/reader_draw.cpp`) | Raw `glGenFramebuffers`, `AddCallback(pushBlendModeCb)`, and `fillMeshClippedToRect` + `PrimReserve` in UI files | Move FBO thumbnail/ink-preview baking and clipped-image mesh baking into Relay's non-UI render layer over `rigCompositor` / `VectorMeshCache` (**Step 5**). |

### B. ImGui leaking into non-UI CODE packs

| Pack / File | Violation | Disposition |
|---|---|---|
| `rigVectorEditor` (`CurveEditor.{h,cpp}`) | Hard `#include <imgui.h>` in a pure geometry CODE pack (`CCurve` lives in `rigComponent`) | **Done (Step 2):** Moved `CurveEditor.{h,cpp}` into `rigImGui`, deleted `rigVectorEditorCurve`, removed from Gate D allowlist. |
| `rigMidi` (`PianoRollWindow.{h,cpp}`) | Hard `rigImGui` dependency in `pack.json` with no optional CMake guard | **Done (Gate D):** Piano roll compiles only when `TARGET rigImGui` (`RIGMIDI_HAS_IMGUI`); MIDI IO is UI-free. |
| `rigSerial` / `rigGrbl` (`SerialMonitorWindow`, `GrblSerialPanel`) | Optional UI sources already CMake-gated; imgui includes unguarded in source | **Done (Gate D):** `*_HAS_IMGUI` wraps + checker skips guarded includes; removed from allowlist. |
| `rigVarFont` (`VarFontAxesUi`, `ScopeMonitor`) | Optional ImGui axis editor / scope chrome | **Done (Gate D):** Includes behind `RIGVARFONT_HAS_IMGUI`; removed from allowlist. |
| `rigArtboards` | Hard `rigImGui` dependency in a mixed pack | **Done (Gate D + Phase 5):** Retired from all manifests/catalog; remaining legacy checkout guards ImGui sources behind `RIGARTBOARDS_HAS_IMGUI` (**Gate D allowlist is now zero**). |
| `rigMeshEdit`, `rigNetScan`, `rigMarkdown` | `rigImGui` listed in `pack.json` despite non-`*Ui` names | **Done (Gate D):** Optional UI sources compiled only when `TARGET rigImGui` behind `*_HAS_IMGUI` (dead imgui include dropped from `MeshPick.cpp`); removed from allowlist. |
| `rigCodeEditor`, `rigAgentty`, `rigColibri` | Call `registerSystem` inside UI packs | **Done (Gate C):** Moved `syncCodeBuffers` / `m_window->tick()` polling onto `IPack::update(float)`; Gate C now covers all three with zero allowlist. |

## Target SUDE Vector Render Architecture

### Layer 1: Pure CPU Tessellation Cache (`packs/rigVectorEditor/src/VectorMeshCache.{h,cpp}`)

Zero GL, zero ImGui, zero `rigPlotter` session dependency (depends only on `rigComponent::CPath`, `PathFlatten`, and `PathFillRegions`):

- **`VectorMeshCache`**:
  - `hashPathGeometry(const ecs::CPath&, float tolMm)` -> 64-bit FNV-1a content hash.
  - `contours(path, geomHash, tolMm)` -> cached flattened contours.
  - `fillMesh(path, geomHash, tolMm, rule)` -> cached Clipper2 + earcut `pathEdit::FillMesh`.
  - `strokeMesh(path, geomHash, style, tolMm)` -> cached offset `pathEdit::FillMesh`.
  - `dashContours(contours, geomHash, dash, dashOffsetMm)` -> cached dashed polylines.
  - `beginFrame()` / `pruneUnused()` generation sweep so deleted paths free automatically; `clear()` on document switch.
- Usable by GL FBO baking, Show-mode `IRenderer` drawing, `TracePreview`, `Relay`, PDF/SVG analysis, and headless smoke tests.

### Layer 2: UI-Free GL/GLES2 SUDE Vector Scene Renderer (`packs/rigCompositor/src/VectorSceneRenderer.{h,cpp}`)

Zero ImGui, zero `VectorDoc` / `rigPlotter` dependency (depends only on `rigCompositor` + `rigVectorEditor` + `rigPlotComponent` + `MEcs`), usable by plotter and non-plotter hosts alike:

1. `pathEdit::VectorMeshCache.{h,cpp}` lives in **`rigVectorEditor`** (pure CPU math, zero GL/ImGui).
2. `compositor::SolidFillDrawer.{h,cpp}` in **`rigCompositor`** provides GLES2-safe `fillTriangles`, `fillPolylineRibbon`, `fillRect`, `strokeRect`, `strokeLine`, and `drawTexturedRect` with reusable scratch buffers.
3. `compositor::VectorSceneRenderer.{h,cpp}` in **`rigCompositor`** reads `CPlotLayer`, `CPaths`, `CTexts`, `CImages`, and `CCompositePass` directly from `MEcs`:
   - `bakeTexture(ecs, layers, paperW, paperH, opts)` bakes placed images, masked `CCompositePass` layers (cached per-layer hash), vector fills/strokes (via `VectorMeshCache`), and shaped `CTexts` into a cached MSAA/resolved FBO texture keyed by full-scene content hash + quantized LOD scale (capped for Pi/GLES2 VRAM). Panning and idling skip all tessellation and GL draws.
   - `drawToCurrentFramebuffer(ecs, layers, paperW, paperH, viewW, viewH, opts)` provides Show-mode SUDE `Draw` direct framebuffer blitting with `rigImGui` detached.
4. In **Author mode**, `rigVectorUi` (`VectorArtboardOverlay` now, `VectorDocTabWindow` in Phase 5) simply binds `bakeTexture(...)` with `dl->AddImage` and overlays only lightweight editor chrome (`Canvas2D`, `PathChrome`, `Gizmo2D`, `Rulers`, selection outlines, text caret, offset preview rings).

### Layer 3: Thin `*Ui` Viewports

- **`rigVectorUi`**:
  - Zero `Compositor`, zero `SolidFillDrawer`, zero `fillMesh` / `strokeMesh`, zero `PrimReserve`, zero `CBedView`.
  - Requests the vector scene FBO texture for the current visible viewport/page rect at the current zoom (clamped to `maxGlTextureSize()` so zooming in stays crisp without blowing Pi VRAM), displays it via `dl->AddImage`, and draws selection outlines, text editing caret, offset preview rings, `Rulers`, `PathChrome`, and `Gizmo2D` on top.

## Machine Gates (`tools/check-invariants.sh`)

Enforced on every run of `tools/check-invariants.sh` so new leaks fail immediately:

1. **No GL pipelines / FBOs / `ImDrawList::AddCallback` in `packs/*Ui/src/`** (zero allowlist).
2. **No `Compositor` / `SolidFillDrawer` / `fillMesh` / `strokeMesh` / `PrimReserve` in `packs/*Ui/src/`** (zero allowlist).
3. **No `registerSystem` in `packs/*Ui/src/`, `rigCodeEditor`, `rigAgentty`, `rigColibri`** (zero allowlist).
4. **No unguarded `#include <imgui.h>` in non-UI packs** (zero allowlist; checks every pack outside `*Ui`, `rigImGui`, `rigImTui`, `rigNodeEditor`, `rigCodeEditor`, `rigAgentty`, `rigColibri`, `rigDocumentShell`, skipping `#if* *_HAS_(RIG)?IMGUI` guarded includes).

## Execution Steps

1. **Guardrails + Plan (DONE):** Added machine gates to `tools/check-invariants.sh`, documented the rule in `AGENTS.md` and `docs/contract/ui.md`, and updated `docs/plan_2d_chrome.md` Phase 3.4.
2. **Step 1 (DONE - Phase 3 complete):**
   - Added `pathEdit::VectorMeshCache.{h,cpp}` in `rigVectorEditor` (pure CPU, zero GL/ImGui).
   - Upgraded `compositor::SolidFillDrawer` with GLES2-safe ribbons/rects/textured quads and added UI-free `compositor::VectorSceneRenderer.{h,cpp}` in `rigCompositor` (FBO texture bake + Show-mode `drawToCurrentFramebuffer`, zero ImGui, zero `rigPlotter` dependency).
   - Removed `packs/rigVectorUi/src/VectorSceneRenderer.{h,cpp}` and migrated `VectorArtboardOverlay` to present `compositor::VectorSceneRenderer::bakeTexture(...)` + thin editor chrome (`rigVectorUi` passes all `check-invariants.sh` gates with zero allowlist entries).
   - Verified `example-svgEditor`, `PaintPlotter`, `Relay --smoke-layout`, `compositor_smoke`, `surface_smoke`, and `tools/check-invariants.sh`.
3. **Step 2 (DONE):** Migrated `TracePreview` (`rigTraceUi`) onto `compositor::VectorSceneRenderer` (Gate B allowlist is now zero) and moved `CurveEditor.{h,cpp}` from `rigVectorEditor` to `rigImGui` (removed from Gate D allowlist).
4. **Step 3 (DONE):** Moved `BedPathGpuPresenter` out of `rigPlotterUi` into UI-free `packs/rigPlotter/src/BedPathRenderer.{h,cpp}` (cached FBO `bakeTexture` + Show-mode `drawToCurrentFramebuffer`), switched `PlotterMainView` to `dl->AddImage`, and removed `BedPathGpuPresenter` from Gate A's allowlist.
5. **Step 4 (DONE):** Extracted `pixel::ModelPreviewRenderer.{h,cpp}` into UI-free `rigPixelPlotter` and thinned `PpModelPreviewWindow` to `addImagePresent` + orbit chrome (**Gates A, B, and C now all have zero allowlist entries**).
6. **`rigTraceUi` follow-up (DONE):** Moved per-plate scene build to UI-free `trace::buildPreviewScene` in `rigTrace`; split `TracePanel` / `TracePreview` chrome into helpers; catalog entry references `VectorSceneRenderer`.
7. **Step 5 (DONE):** Relay `src/render/` owns GL/FBO/`AddCallback`/`PrimReserve`, and page thumbs bake via SUDE `VectorSceneRenderer`:
   - `GlColorTarget`, `PreviewBlend`, `ClippedImageDraw`, `PageThumbBake` (ImDrawList fallback)
   - `PageSceneBuilder` + `PageThumbSceneBake` - page -> `CPlotLayer`/`CPaths`/`CTexts`/`CImages` -> `bakeTexture` -> thumb FBO
   - Links **rigCompositor**. ImDrawList thumb bake remains only as fallback if the scene bake fails.
8. **Gate C + Gate D burn-down (DONE — all allowlists zero):** Removed all 8 packs (`rigSerial`, `rigGrbl`, `rigMidi`, `rigVarFont`, `rigNetScan`, `rigMarkdown`, `rigMeshEdit`, `rigArtboards`) from Gate D via `*_HAS_IMGUI` guards + CMake optional UI sources; moved `rigCodeEditor`, `rigAgentty`, and `rigColibri` frame polling from `registerSystem` to `IPack::update(float)` and expanded Gate C to enforce them. Texture upload/lifecycle for plotter/pixel `*Ui` now goes through `rigImage`. **Gates A, B, C, and D all enforce with zero legacy allowlists.**
