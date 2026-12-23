# Packs catalog

RigKit packs. Operational detail (naming, pinning, examples, CI, scaffold): [`packs/README.md`](../packs/README.md). How to create/use a pack: [packs.md](packs.md), [packs_using.md](packs_using.md).

**One id.** Spoken name = folder under `packs/` = `pack.json` `"name"` = `app.json` dependency `"name"` = CMake target.

Survey this list before scaffolding a new pack. Prefer growing an existing seam.

Packs usually start **private** and graduate to **public** when mature. Host aggregate docs only fetch public remotes listed in [`docs/api/pack-remotes.txt`](api/pack-remotes.txt). Want a private pack released? Open an issue on [RigKit](https://github.com/rigkid/RigKit/issues) and name it.

## Known

In-org packs are separate remotes in the [rigkid](https://github.com/rigkid) org. **Host basics** (submodules): `rigComponent`, `rigSystems`, `rigProject`, `rigImGui` (plus `rigProjectComponent`). Other packs: local clone or CPM at a pinned `ref`.

### Core / distribution (host basics)

| Pack | Remote | Role |
|------|--------|------|
| **rigComponent** | [rigkid/rigComponent](https://github.com/rigkid/rigComponent) | Data-only generic sketch PODs - no systems (`CPath` / `rig.geometry.path`; `CUiPanel` / `CUiGroup` / `CUiControl` / `CUiAction` for `rig.ui.*`; `CScreenCast` / `CScreenCastReceive` / `CCastReceiver` for cast send/receive + discovery). Domain decks live in **rigShowComponent**, **rigCadComponent**, **rigMusicComponent**, **rigAnimComponent**. |
| **rigSystems** | [rigkid/rigSystems](https://github.com/rigkid/rigSystems) | Update/Draw systems over that data |
| **rigProjectComponent** | [rigkid/rigProjectComponent](https://github.com/rigkid/rigProjectComponent) | Project envelope PODs (`CProject`, `CPage`, `FaceInsets`) - data pack |
| **rigProject** | [rigkid/rigProject](https://github.com/rigkid/rigProject) | `.rig` document IO + deferred load/save (document = portable `.rig`, or `.rigz` when files travel with it; this pack writes the JSON) |
| **rigGui** | [rigkid/rigGui](https://github.com/rigkid/rigGui) | Toolkit-free GUI shell (`GuiShell`): commands, active document context, panel IDs, workspaces, file dialogs, opt-in `LayerModel`, and `rig.ui.*` `.rig` codecs (`CUiPanel` / `CUiGroup` / `CUiControl` / `CUiAction`). Shared across `rigImGui`, `rigImTui`, and web chrome. |
| **rigImGui** | [rigkid/rigImGui](https://github.com/rigkid/rigImGui) | UI fulfillment (`IMui`); host shell; Properties catalog; presents visible `CUiPanel` surfaces; themes/fonts. Standard chrome: Toolbar (`registerToolAction`), Camera View, Host Layers/Scene, `StackListChrome` / `LayerEyeLock` for Layers-style stacks. Chrome labels apply TTF `kern` pairs (GPOS via `Mui::setChromeKernFn` / VarFont). |
| **rigImTui** | [rigkid/rigImTui](https://github.com/rigkid/rigImTui) | GPU character-grid compositor `IMui` - cell chrome over a live GL present (Player/Viewer ImTui habit). Swap with **rigImGui** via Preferences > Interface (Chrome row) / `--tui` / `--imgui`. Not ggerganov/imtui. |
| **rigGraphLayout** | [rigkid/rigGraphLayout](https://github.com/rigkid/rigGraphLayout) | Layered Sugiyama DAG layout over variable-sized boxes (`layoutDag`: top-left boxes + border-clipped edge polylines). Zero UI / GPU / PDF deps. Vendors the MIT core of CyberZHG/GraphLayout. |

### 3D / mesh

| Pack | Remote | Role |
|------|--------|------|
| **rig3D** | [rigkid/rig3D](https://github.com/rigkid/rig3D) | Portable 3D scene `.rig` codecs (`CMesh`, `CSpline3d`, `CNurbsSurface`, `CCamera`, `CLight`, `CRenderMaterial`, `CRenderEnvironment`). GL-free; **rigComponent** only. Register beside **rigRender3D** / **rigMeshEdit** / **rigManifold** consumers |
| **rigRender3D** | [rigkid/rigRender3D](https://github.com/rigkid/rigRender3D) | GLES mesh present over `CCamera` + `CMesh` (depends on **rig3D**) |
| **rigVaseRenderer** | [rigkid/rigVaseRenderer](https://github.com/rigkid/rigVaseRenderer) | VaseR GPU SDF strokes after [VASEr](https://tyt2y3.github.io/vaser-web/) - one quad per segment; GLES2 floor |
| **rigObj** | [rigkid/rigObj](https://github.com/rigkid/rigObj) | Wavefront OBJ / `CMesh` (tinyobjloader) |
| **rigAssimp** | [rigkid/rigAssimp](https://github.com/rigkid/rigAssimp) | Optional Assimp multi-format to `CMesh` (**leaf** - nothing depends on it; not Pi-default) |
| **rigMeshEdit** | [rigkid/rigMeshEdit](https://github.com/rigkid/rigMeshEdit) | ImGuizmo TRS, face pick/paint, extrude; OBJ + `.rig` scene |
| **rigAtlas** | [rigkid/rigAtlas](https://github.com/rigkid/rigAtlas) | xatlas UV unwrap + chart packing over `CMesh` (writes `texcoords`, splits seam vertices). CPU bake in Setup. **Leaf.** |

### Sim

| Pack | Remote | Role |
|------|--------|------|
| **rigSimComponent** | [rigkid/rigSimComponent](https://github.com/rigkid/rigSimComponent) | Sim PODs. DATA ONLY. `CRigidbody` speaks `rig.sim.rigidbody`; `CSimShape` speaks `rig.sim.collider`; `CSimJoint` speaks `rig.sim.joint`; `CParticleEmitter` speaks `rig.sim.particle_emitter`. Cloth, wind, plane, and shape are `x.rigkit.sim.*` |
| **rigPhysics** | [rigkid/rigPhysics](https://github.com/rigkid/rigPhysics) | Sim step trunk. `ISimBackend` + `SPhysics`, kinematic `SJointKinematics`, and the `rig.sim.rigidbody` / `collider` / `joint` codecs. No engine. A leaf registers during setup |
| **rigJolt** | [rigkid/rigJolt](https://github.com/rigkid/rigJolt) | Jolt Physics leaf. Vendors Jolt, registers `JoltBackend` with **rigPhysics**. Sphere and Box bodies (static, dynamic, kinematic), Slider / Hinge / Fixed constraints for `CSimJoint` between bodies with a dynamic one, cloth. **Leaf.** Pi: soft bodies are single-threaded; keep grids small; a constraint chain is moderate, so keep joint counts low |
| **rigParticles** | [rigkid/rigParticles](https://github.com/rigkid/rigParticles) | ECS particle sim + instanced billboard present over `CParticleEmitter` (`rig.sim.particle_emitter`). GPU ping-pong `Rgba32f` via **rigRendering** + **rigGL** when float FBO + VTF are supported, with automatic CPU SoA fallback. **Leaf.** |

Teaching apps: `packs/rigJolt/examples/cloth`, `packs/rigParticles/examples/example-particles`. Hosts list the leaf; the trunk and data pack come in through `pack.json`.

### Nodes

| Pack | Remote | Role |
|------|--------|------|
| **rigNodeComponent** | [rigkid/rigNodeComponent](https://github.com/rigkid/rigNodeComponent) | Node-graph PODs (`CNodeGraph`) + pure graph helpers - data pack |
| **rigNode** | [rigkid/rigNode](https://github.com/rigkid/rigNode) | Node graph code - evaluation, `SGraphEval`, catalog, live-value buses (`NodeLiveBus`: tempo/picture/presence/pose for `mod.*` nodes - not Mixer FX, not XY scope). Reads `mod.audio` / `mod.note` / `mod.cv` from **rigAudioBus**. Also builds `rigNodeBus` (bus TU only). |
| **rigNodeEditor** | [rigkid/rigNodeEditor](https://github.com/rigkid/rigNodeEditor) | ImGui node editor over `CNodeGraph` |

Artist guide: [nodes.md](nodes.md).

### Plot / vector / machine

| Pack | Remote | Role |
|------|--------|------|
| **rigPlotComponent** | [rigkid/rigPlotComponent](https://github.com/rigkid/rigPlotComponent) | Plotter PODs (`CPaths` bags, layers, zones, pen, path-edit selection; commands are `CPath` from **rigComponent**) + per-`MEcs` `PlotFormatRegistry` / `PlotPipelineRegistry` (not ECS systems) |
| **rigColorspace** | [rigkid/rigColorspace](https://github.com/rigkid/rigColorspace) | RGB + CMYK color POD, optional `ink`, paint fill/stroke refs, swatch library, and SVG/paint modifier `.rig` codecs (`CPaintClip` / `CPaintMask` / `CPaintPattern` / `CPaintFilter` / ...) |
| **rigCompositor** | [rigkid/rigCompositor](https://github.com/rigkid/rigCompositor) | FBO layer compositor - SVG blend modes + path masks |
| **rigSvg** | [rigkid/rigSvg](https://github.com/rigkid/rigSvg) | SVG import/export / `ParsedPathDoc` / paints. Registers `.svg` on `PlotFormatRegistry` in `setup()` |
| **rigViewWrite** | [rigkid/rigViewWrite](https://github.com/rigkid/rigViewWrite) | SVG of the focused view framing (`CViewFrame`). Leaf on **rigSvg** + **rigImGui**. G-code emit later. |
| **rigPdfWrite** | [rigkid/rigPdfWrite](https://github.com/rigkid/rigPdfWrite) | PDF emit from `CPage` / paths / text; Separation / overprint / PDF/X. Shapes `CText` via ImVarFont `varfont_core` (+ optional system HarfBuzz). **Leaf.** |
| **rigPdfRead** | [rigkid/rigPdfRead](https://github.com/rigkid/rigPdfRead) | PDF page boxes and RGBA rasters for an outside file, plus the placed-page POD and PDF import onto sheets (needs rigLayout). **BSD-3-Clause.** Pins [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries) (no in-tree compile). **Pi:** glibc `linux-arm64` / `linux-arm` prebuilt — a device with an older glibc will not load it. |
| **rigIdml** | [rigkid/rigIdml](https://github.com/rigkid/rigIdml) | InDesign IDML read and write: parse, map to ECS (pages, frames, styles, stories), bake, raster of linked art. Zip via `miniz`. |
| **rigStoryComponent** | [rigkid/rigStoryComponent](https://github.com/rigkid/rigStoryComponent) | Story PODs - `rig.story.flow` / paragraph / table / named styles. DATA ONLY |
| **rigLayoutComponent** | [rigkid/rigLayoutComponent](https://github.com/rigkid/rigLayoutComponent) | Layout PODs - master / facing / visual styles / frame chain / book binding (`CBookBinding`, `CBookPublication`). DATA ONLY |
| **rigLayout** | [rigkid/rigLayout](https://github.com/rigkid/rigLayout) | Paginate story onto `CPage` + `CText` (Setup bake). Files book binding codecs. Spine maths: `computedSpine`. Product host **Relay** ([GitBruno/relayout](https://github.com/GitBruno/relayout)) lives out of tree |
| **rigDxf** | [rigkid/rigDxf](https://github.com/rigkid/rigDxf) | DXF / typed POD (`CPath` / `CArc` / `CEllipse` / `CSpline`) + `ParsedPathDoc` flatten. Registers `.dxf` on `PlotFormatRegistry`. **GPL-2.0-or-later** (dxflib) |
| **rigGCode** | [rigkid/rigGCode](https://github.com/rigkid/rigGCode) | `CPaths` / G-code text emit/import (no serial). Registers `.gcode`/`.nc`/`.ngc` import on `PlotFormatRegistry` and emit on `PlotEmitRegistry` |
| **rigGrbl** | [rigkid/rigGrbl](https://github.com/rigkid/rigGrbl) | GRBL lines over **rigSerial** / **rigNet** Telnet / WebSocket (**leaf**) |
| **rigPlotter** | [rigkid/rigPlotter](https://github.com/rigkid/rigPlotter) | VectorDoc vector session over PODs + `.rig`. Hard deps: **rigPlotComponent** / **rigProject**. Formats, finders/processors/generators, and G-code emit opt in via registries (MIT plotter no longer transitively pulls GPL finders/DXF) |
| **rigPlotterUi** | [rigkid/rigPlotterUi](https://github.com/rigkid/rigPlotterUi) | Plotter Kit panels on rigImGui. Direct deps include **rigPlotFinders** / **rigPlotProcessors** / **rigGCode**; menus gate on `canImportFormat` / `canExportFormat` |
| **rigVectorUi** | [rigkid/rigVectorUi](https://github.com/rigkid/rigVectorUi) | Artboard Kit (toolbar / tabbed document canvas / layers / properties / Pathfinder / Align) over VectorDoc. Links **rigPlotter** + **rigVectorEditor** + **rigImGui**. Import/Export menus gate on registered formats |
| **rigPlotFinders** | [rigkid/rigPlotFinders](https://github.com/rigkid/rigPlotFinders) | First-party MIT image to stroke finders (hatch / Contours / Curve Fit / spirals / Voronoi / Maze / Composite). Registers greyscale raster + MIT finders on `PlotPipelineRegistry`. **MIT** |
| **rigPotrace** | [rigkid/rigPotrace](https://github.com/rigkid/rigPotrace) | Potrace bitmap to vector leaf (`potrace::runPotrace`). Registers `PlotFinderType::Potrace` on `PlotPipelineRegistry`. **GPL-2.0-or-later** - vendors Potrace |
| **rigPlotStamp** | [rigkid/rigPlotStamp](https://github.com/rigkid/rigPlotStamp) | Stamp grid / ink separation / corners / calibration sheets. Registers onto `StampRegistry` + `stamp::` document helpers. **MIT** |
| **rigTrace** | [rigkid/rigTrace](https://github.com/rigkid/rigTrace) | Raster to colour-plate stack - one ink per plate, classified `rig.geometry.*` shapes per island (Line first; Expand fills to Rect; Arc / Ring), field / holes / complete-under, then Schneider fit on leftovers. Includes UI-free `buildPreviewScene` for `VectorSceneRenderer`. CODE ONLY. Outline pulls **rigPotrace** (GPL). MIT |
| **rigTraceUi** | [rigkid/rigTraceUi](https://github.com/rigkid/rigTraceUi) | Trace panel + pan/zoom preview over `compositor::VectorSceneRenderer`. Raster in, `TraceSettings` / `TraceStack` out. Links **rigTrace** + **rigCompositor** (MIT) |
| **rigComposition** | [rigkid/rigComposition](https://github.com/rigkid/rigComposition) | Image composition read - `CComposition` lines / salient mass / ranked template scores over `rigkit::pixel::Raster`. DATA + pure helpers, first-party analysis (no OpenCV). **Leaf** |
| **rigPictureGate** | [rigkid/rigPictureGate](https://github.com/rigkid/rigPictureGate) | Picture-book layout findings (trim, reading order, mass, contrast, ink overlap) + pure helpers over text frames and `CComposition`. No UI, no systems. **Leaf** |
| **rigPlotProcessors** | [rigkid/rigPlotProcessors](https://github.com/rigkid/rigPlotProcessors) | Prepare pipeline (merge / sort / simplify) + per-layer path effects. Registers onto `PlotPipelineRegistry` |
| **rigPlotGenerators** | [rigkid/rigPlotGenerators](https://github.com/rigkid/rigPlotGenerators) | Path generators (cropmarks / border / grid / shape fill). Registers onto `PlotPipelineRegistry` (stamp corners moved to **rigPlotStamp**) |
| **rigVectorEditor** | [rigkid/rigVectorEditor](https://github.com/rigkid/rigVectorEditor) | UI-free vector editing: `CPathEditSelection`, `PathEditOps`, `PathFitOps`, `PathTools`, `SelectionBounds`, booleans, offset, text outlines, mesh cache |

Integration app: `packs/rigPlotter/examples/plot`. SVG IO pack example: `packs/rigSvg/examples/svg`. DXF IO pack example: `packs/rigDxf/examples/example-dxf`.

### Pixel

| Pack | Remote | Role |
|------|--------|------|
| **rigPixelComponent** | [rigkid/rigPixelComponent](https://github.com/rigkid/rigPixelComponent) | Pixel PODs (source, canvas, effect chain envelope + `PixelEffectRegistry` + `PixelFormatRegistry`, rasters, `CPixelBrush`). DATA ONLY, zero FX/video/node deps |
| **rigPixelFx** | [rigkid/rigPixelFx](https://github.com/rigkid/rigPixelFx) | Built-in GENERATE / IMAGE / DRAW effects filed on `PixelEffectRegistry` with CPU and GPU runners, options codecs, portable GLSL shaders, and the ISF host. Open seams: `PixelEffectCodec`, `registerFrameStream`, `registerIsfSearchPath`. Still IO via **rigImage**. Optional leaves: **rigVideo**, **rigAudioBus**, **rigObj**, **rigPainty**, **rigVarFont**, **rigTrueType**. No **rigPlate** dependency |
| **rigPlate** | [rigkid/rigPlate](https://github.com/rigkid/rigPlate) | Plate artful video codec and PLS1 live stream over the standalone `plate` library. With **rigPixelFx** loaded, `registerPlateFx` files the Compression effects and the `.plate` movie stream on that pack's registries, so **rigPixelFx** never links it. Optional leaf: **rigVideo** (movie to `.plate` conversion) |
| **rigPainty** | [rigkid/rigPainty](https://github.com/rigkid/rigPainty) | Painterly ETF / flow-based DoG / Hertzmann canvas SBR + `PaintStrokes` finder leaf (registers `PlotFinderType::PaintStrokes` on `PlotPipelineRegistry`). Optional lindemeier/painty submodule. **MIT** |
| **rigPixel** | [rigkid/rigPixel](https://github.com/rigkid/rigPixel) | PixelDoc pipeline trunk + SUDE systems (`SPixelUpdate`, `SPixelRender`), layers, painting (`BrushGpu`), selection, `.rig` codecs, and `ModelPreviewRenderer`. Optional leaves: **rigVideo**, **rigPlate**, **rigPsd**, **rigPdfWrite**, **rigScope** |
| **rigPixelUi** | [rigkid/rigPixelUi](https://github.com/rigkid/rigPixelUi) | Kit UI panels (document windows, Canvas, Layers, Brushes, Colour, Generate) + per-`MEcs` `PixelStepUiRegistry`. `Options::ownShell=false` for hosts that keep their own shell. Optional **rigPixelFx** (built-in step drawers) and **rigObj** (Model Preview) |
| **rigPsd** | [rigkid/rigPsd](https://github.com/rigkid/rigPsd) | Layered 8-bit RGB/CMYK PSD read/write. Format model only. **Zero-dep leaf.** |
| **rigGenImageComponent** | [rigkid/rigGenImageComponent](https://github.com/rigkid/rigGenImageComponent) | Image-generation request PODs (`CGenImageJob`) + `.rig` codec. DATA ONLY. Speaks `rig.genimage.request`. |
| **rigGenImage** | [rigkid/rigGenImage](https://github.com/rigkid/rigGenImage) | Image-generation **trunk**: plain `GenImageRequest`, `IGenImageBackend` registry, `GenImageService` job queue, and the built-in Hugging Face backend (FLUX.1-schnell / Kontext-dev / Fill-dev, libcurl HTTPS, token from `HF_TOKEN` env only). No UI. Opt-in; Pi needs libcurl. Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigStableDiffusion** | [rigkid/rigStableDiffusion](https://github.com/rigkid/rigStableDiffusion) | Local image-generation leaf on **rigGenImage**: pinned prebuilt `sd-cli` from [stable-diffusion.cpp](https://github.com/leejet/stable-diffusion.cpp) run out of process, weights from the shared `diffusion` model lane, reports the actual backend and device. CODE / IO, **leaf**. **Pi risk** (CPU diffusion is minutes per image; no arm64 prebuilt; keep off lean show installs). |

Product app **PixelPlotter** lives out of tree (e.g. next to RigKit), not under `examples/`. See [apps.md](apps.md). Thin host - packs own pipeline + UI.

### FGF / print

| Pack | Remote | Role |
|------|--------|------|
| **rigPrintComponent** | [rigkid/rigPrintComponent](https://github.com/rigkid/rigPrintComponent) | FGF print PODs (`CPrintMachine` / `Material` / `Process` / `Compression` / `Job` / `Host`). DATA ONLY. Speaks `rig.print.*` |
| **rigSlice** | [rigkid/rigSlice](https://github.com/rigkid/rigSlice) | GingerSlicer / Orca **CLI** (external process, not vendored) + hot-stack Z compression post-pass + FDM / bead toolpath to `CMesh` + built-in StrandSim. **Leaf. Desktop FGF - Pi risk.** |
| **rigPBD** | [rigkid/rigPBD](https://github.com/rigkid/rigPBD) | Strand bake leaf over [InteractiveComputerGraphics/PositionBasedDynamics](https://github.com/InteractiveComputerGraphics/PositionBasedDynamics) XPBD. A/B with **rigSlice** StrandSim. Depends on **rigPrintComponent** + **rigSlice** (shared sampler). **Leaf. Desktop FGF - Pi risk.** |
| **rigMoonraker** | [rigkid/rigMoonraker](https://github.com/rigkid/rigMoonraker) | Moonraker HTTP / WS leaf for Klipper hosts (G1). Upload gcodes, start/pause/cancel, script macros, status. Depends on **rigNet** + **rigPrintComponent**. **Leaf.** |
| **rigWebView** | [rigkid/rigWebView](https://github.com/rigkid/rigWebView) | OS web-view leaf. Embed a URL in a native parent (WebView2 on Windows; stub elsewhere). Used by FCG-Designer for G1OS (`http://g1os.local/`). No ImGui. **Leaf. Pi: stub until WebKit.** |

Product apps **RigSlicer** (mesh/STEP slice) and **FCG-Designer** (FullControl-style designed paths) live out of tree, not under `examples/`. Drop STEP/mesh; Ginger tessellates STEP. Do not grow **rigAssimp** / **rigGCode** for AP214 or pellet slice.

### Document hosts (Viewer / Player)

| Pack | Remote | Role |
|------|--------|------|
| **rigDocumentShell** | [rigkid/rigDocumentShell](https://github.com/rigkid/rigDocumentShell) | Document-host chrome (Viewer/Player): File Open `.rig`, skipped keys, Edit Mode defaults, `PagesWindow`. Not load/serialize; not present/play. |

### Audio / music

| Pack | Remote | Role |
|------|--------|------|
| **rigShowComponent** | [rigkid/rigShowComponent](https://github.com/rigkid/rigShowComponent) | Show deck + analysis PODs (`CVisualizer` / `CAudioAnalysis` / `CPictureAnalysis`). DATA ONLY. Files `rig.visualizer.deck`, `rig.audio.analysis`, and `rig.picture.analysis`. `packs/rigShowComponent/examples/visualizer` plays `.rig` presets. |
| **rigVisionComponent** | [rigkid/rigVisionComponent](https://github.com/rigkid/rigVisionComponent) | Vision request PODs (`CVisionDevice` / `CVisionModel` / `CVisionDetect` / `CVisionSegment` / `CVisionPose` / `CVisionDepth`) plus `rig.vision.*` `.rig` codecs. DATA ONLY. Peer CODE leaves: **rigHailo** (HEF), **rigOnnx** (`.onnx`). Planned Pi LLM leaf: **rigHailoGenAI** (`hailo-ollama` on Pi 10H). |
| **rigHailo** | [rigkid/rigHailo](https://github.com/rigkid/rigHailo) | Hailo NPU vision leaf (Pi 5 + AI HAT+ 2 Hailo-10H / AI HAT+ Hailo-8/8L): HEF arch compatibility, async HailoRT pose & detect inference, CPU letterbox / YOLOv8-pose / Hailo-NMS decoders, and optional `rigNodeBus` `PoseBus` publish. Honest unavailable status on desktop / no-HAT. `.rig` codecs live on **rigVisionComponent**. Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigOnnx** | [rigkid/rigOnnx](https://github.com/rigkid/rigOnnx) | ONNX Runtime vision peer leaf over `rigkit::pixel::Raster` (`Session`, `rasterToNchwRgb`, `FaceMeshRunner`). Pins prebuilt MIT [microsoft/onnxruntime](https://github.com/microsoft/onnxruntime) (Windows, Linux x64/arm64 Pi 5, macOS arm64); zero OpenCV or ImGui. Reads `rigVisionComponent` PODs; `.onnx` from the shared `vision/` model store. No `rig.onnx.*` schema. Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigMusicComponent** | [rigkid/rigMusicComponent](https://github.com/rigkid/rigMusicComponent) | Music clock / transport PODs (`CMusicClock` / `CMusicTransport`). DATA ONLY. Speaks `rig.music.*`. Codecs file from **rigAudio**. |
| **rigAnimComponent** | [rigkid/rigAnimComponent](https://github.com/rigkid/rigAnimComponent) | Tween / LFO / binding PODs (`CTween` / `CModLfo` / `CModBinding`). DATA ONLY. Advance and codecs are **rigSystems**. `CCurve` stays on **rigComponent**. |
| **rigAudio** | [rigkid/rigAudio](https://github.com/rigkid/rigAudio) | Audio in and out (miniaudio). Owns `rigAudioBus` (zero-miniaudio target: `AudioBusValues` / `AudioSpectrum` / `CvBusValues`). Capture publishes there; playback `Mixer` renders `ISynth` sources, `AudioFile` voices, `ISendFx` sends; polled `BeatClock` follows `CMusicTransport`. **Trunk** for synth leaves and **rigScope**. No hard dep on **rigNode**. |
| **rigFft** | [rigkid/rigFft](https://github.com/rigkid/rigFft) | The one FFT owner: real-input `RealFft` plans of any size (vendored pocketfft behind a facade) and a real-time `PartitionedConvolver` for long impulses. CODE ONLY, **leaf** with no pack dependencies. No pack outside **rigFft** writes or includes an FFT. Example `example-fft` (benchmark); headless check `fft_smoke`. **Pi risk** until measured on the floor board. |
| **rigScope** | [rigkid/rigScope](https://github.com/rigkid/rigScope) | XY oscilloscope **leaf** on **rigAudio**: `publishScopeLayer` bag + `XyScopeSynth` (stereo X/Y on the Mixer or a second card). Not the rigAudio `AudioBus`; not Mixer send FX. |
| **rigOpen303** | [rigkid/rigOpen303](https://github.com/rigkid/rigOpen303) | TB-303 bassline `ISynth` - Open303 DSP (MIT) fetched pinned; accent / slide, normalized params. **Leaf.** |
| **rigVst** | [rigkid/rigVst](https://github.com/rigkid/rigVst) | Bidirectional VST leaf on **rigAudio**: ShaderLibrary-shaped `VstRegistry` (`data/vst3/<pack>/`, load-by-id), `ISynth` / `ISendFx` host, `add_rig_vst3_plugin` export into the same tree. Optional Steinberg SDK host (`RIGKIT_VST3_FETCH_SDK`). **Leaf. GPL-3.0-or-later. Pi risk.** |
| **rigDexed** | [rigkid/rigDexed](https://github.com/rigkid/rigDexed) | Dexed DX7 FM `ISynth` - MSFA + MkI / OPL engines, DX7 `.syx` cartridges. **Leaf. GPL-3.0-or-later.** |
| **rigAudioUi** | [rigkid/rigAudioUi](https://github.com/rigkid/rigAudioUi) | ImGui widgets over **rigAudio**: time rulers, playhead, ClipPool, Sampler (arm/record/stop of the mixer output tap) |
| **rigMidi** | [rigkid/rigMidi](https://github.com/rigkid/rigMidi) | MIDI in/out (WinMM), SMF load/save/play, MIDI clock, node-graph MIDI In/Note/CC, and optional piano-roll window when **rigImGui** is linked. |
| **rigVolca** | [rigkid/rigVolca](https://github.com/rigkid/rigVolca) | Korg volca sample / sample2 Syro transfer + MIDI (notes-to-speed, CC, clock). **Leaf** on **rigAudio** + **rigMidi**. Vendors Korg Syro (BSD-3-Clause). Example `SampleManager`. |

Synth packs fulfill `rigkit::audio::ISynth` from **rigAudio**; sequencing stays with the app (beat clock / transport POD). Same leaf-on-trunk shape as I/O: the app lists the synth; **rigAudio** comes in via `pack.json`.

### I/O / show

Folders stay flat. The tree is `pack.json` dependencies: an app lists a **leaf**, the leaf pulls its **trunk**. There is no `rigWan` - LAN vs WAN is routing, not a pack. Name medium / domain / protocol, not geography. Branch rules: [`packs/README.md`](../packs/README.md#branch-trunk-leaf).

**Trunks (medium / domain)**

| Pack | Remote | Role |
|------|--------|------|
| **rigSerial** | [rigkid/rigSerial](https://github.com/rigkid/rigSerial) | Serial medium - `CSerial` / `rig.io.serial` (`port` / `baud` / `enabled`) + OS port + Serial Monitor `ImGuiPanel`. Example `example-SerialMonitor`. Same shape as **rigOsc** / `COscEndpoint`. Not GRBL, not DMX. GPIO / presence stay out |
| **rigDmx** | [rigkid/rigDmx](https://github.com/rigkid/rigDmx) | DMX512 universe buffer (`DmxBuffer` host-free core + `rigDmx` `IPack` adapter) + `rig.io.dmx` / `rig.dmx.fixture`. No sockets, no USB. Desktop, Pi, and ESP32 (`library.json`). **Trunk, not a leaf.** |

**Protocol leaves** (one wire format each)

| Pack | Remote | Role |
|------|--------|------|
| **rigOsc** | [rigkid/rigOsc](https://github.com/rigkid/rigOsc) | OSC (UDP, optional TCP, optional multicast) + network identity. Show-bus leaves are registered by the app under `/<appName>/<networkId>/`. `oscHost --smoke-osc`. Sibling of serial / DMX, not a child |
| **rigEspnow** | [rigkid/rigEspnow](https://github.com/rigkid/rigEspnow) | ESP-NOW peer send. `Endpoint` / `rig.io.espnow`. Action `espnow.send`. Sibling of **rigOsc** / **rigSerial**, not a Wi-Fi child. No window type. The browser page and desktop `presentUiPanels` both draw the `rig.ui.panel` on the entity. Transport compiles when `RIGKIT_ESP_ESPNOW` is set |
| **rigGrbl** | [rigkid/rigGrbl](https://github.com/rigkid/rigGrbl) | GRBL lines. Depends on **rigSerial**. **Leaf.** |
| **rigMoonraker** | [rigkid/rigMoonraker](https://github.com/rigkid/rigMoonraker) | Moonraker / Klipper. Depends on **rigNet** + **rigPrintComponent**. **Leaf.** Sibling of **rigGrbl**, not a child. |
| **rigSacn** | [rigkid/rigSacn](https://github.com/rigkid/rigSacn) | sACN / E1.31 TX + RX over UDP (`SacnCodec` + `Sacn` host-free core + `rigSacn` `IPack`). Depends on **rigDmx** + **rigNet**. Own cadence / memcmp. Desktop, Pi, and ESP32 (`library.json`). **Leaf.** |
| **rigEnttec** | [rigkid/rigEnttec](https://github.com/rigkid/rigEnttec) | Enttec USB PRO. Depends on **rigDmx** + **rigSerial**. Universe 1, stub port, own cadence / memcmp. **Leaf.** |
| **rigNet** | [rigkid/rigNet](https://github.com/rigkid/rigNet) | Shared IP helpers (`UdpSocket` Winsock / POSIX / ESP32 lwIP, `TcpStream`, `WsClient`). `UdpSocket` + `SocketUtil` build host-free for ESP32 (`library.json`). Trunk for **rigGrbl** and **rigSacn**. Not LAN scan |
| **rigNetScan** | [rigkid/rigNetScan](https://github.com/rigkid/rigNetScan) | LAN TCP connect scan - `CNetScan` / `CNetHost` + `IpScannerWindow`. Example `netscan --smoke-netscan` |
| **rigJoystick** | [rigkid/rigJoystick](https://github.com/rigkid/rigJoystick) | GLFW joystick / gamepad poll - per-frame axes, buttons, press / release edges, normalized gamepad layout. Pi via evdev. **Leaf.** |
| **rigTouch** | [rigkid/rigTouch](https://github.com/rigkid/rigTouch) | Linux evdev Type-B multi-touch plus `injectContacts` / `setExternalFrame` for SDL3 mobile hosts. Per-frame `TouchFrame` (contacts + two-finger pan / pinch). **Leaf.** Pi: user needs `input` group. |
| **rigMobileUi** | [rigkid/rigMobileUi](https://github.com/rigkid/rigMobileUi) | `MobileUiPresenter::drawHud` - lightweight HUD chrome over visible `CUiPanel` (`surface == hud`). Not an `IMui` fulfillment; tool panels stay on **rigImGui**. |
| **rigCapture** | [rigkid/rigCapture](https://github.com/rigkid/rigCapture) | ARKit / ARCore room capture leaf (`CaptureSession`). Honest `available() == false` off device; floorplan export stub returns false until wired. |
| **rigBle** | [rigkid/rigBle](https://github.com/rigkid/rigBle) | BLE laser metre client (`LaserMeterClient`) plus `injectReading` for tests. Feeds verified-dimension flows against capture / BIM data. |
| **rigHttp** | [rigkid/rigHttp](https://github.com/rigkid/rigHttp) | Optional libcurl `HttpClient` (`RIGKIT_HAS_LIBCURL`); `LanRigzSync` and `submitOrder` documented stubs. Depends on **rigNet** when present. |
| **rigFloorplan** | [rigkid/rigFloorplan](https://github.com/rigkid/rigFloorplan) | Floorplan helpers over **rigBimComponent** (capture export target). |
| **rigCabinet** | [rigkid/rigCabinet](https://github.com/rigkid/rigCabinet) | Cabinet placement over **rigCommerceComponent** + BIM PODs. |
| **rigAbletonLink** | [rigkid/rigAbletonLink](https://github.com/rigkid/rigAbletonLink) | Ableton Link to `CMusicClock` / `CMusicTransport`. **Leaf.** **GPL-2.0-or-later** (Link SDK). |
| **rigCast** | [rigkid/rigCast](https://github.com/rigkid/rigCast) | App-to-app AV: video, audio, or both over a RigKit peer. AirPlay / TV stays in **rigScreenCast**. **Leaf.** |
| **rigScreenCast** | [rigkid/rigScreenCast](https://github.com/rigkid/rigScreenCast) | Host-window or `ViewTextureRegistry` cast **send** + **receive** (RigKit peer; AirPlay RX via hard-linked UxPlay). Receive publishes into `ViewTextureRegistry`. POD in **rigComponent**. **Leaf / GPLv3** while UxPlay is linked. Never desktop capture. Google Cast RX still follow-on. |
| **rigEthereum** | [rigkid/rigEthereum](https://github.com/rigkid/rigEthereum) | On-chain art record (`COnChainArt`) + keccak256 / wallet submit intent (existing wallet). **Leaf.** No keys / no broadcast. |

Network DMX uses **rigSacn** (sACN / E1.31); Art-Net is not officially supported.

### Assets

| Pack | Remote | Role |
|------|--------|------|
| **rigAssetLib** | [rigkid/rigAssetLib](https://github.com/rigkid/rigAssetLib) | Offline asset catalog - ULID, roots, tags, favorites, rename / delete / relink. No UI. **Trunk.** |
| **rigAssetUi** | [rigkid/rigAssetUi](https://github.com/rigkid/rigAssetUi) | Content browser chrome over **rigAssetLib**. One `AssetBrowser`; the host owns the window. **Leaf.** |

### Persistence

| Pack | Remote | Role |
|------|--------|------|
| **rigSQLite** | [rigkid/rigSQLite](https://github.com/rigkid/rigSQLite) | SQLite file I/O - amalgamation + `rigkit::sqlite::Db`. No ORM. Example `sqlite --smoke-sqlite`. Host usage: `examples/calendar`. |

### Raster

| Pack | Remote | Role |
|------|--------|------|
| **rigImage** | [rigkid/rigImage](https://github.com/rigkid/rigImage) | Raster decode + PNG/JPEG/BMP/TIFF write (+ ICC / CMYK8 TIFF) via `RasterFile`, plus GLES upload helpers. CPU buffer is `rigkit::pixel::Raster` (`rig.pixel.raster`). Path POD stays `CAssetRef` in **rigComponent**. Example `image --smoke-image`. |
| **rigConvolution** | [rigkid/rigConvolution](https://github.com/rigkid/rigConvolution) | CPU convolution of any rank over `Field` (dense kernel, separable taps, Gaussian), plus 2D `rigkit::pixel::Raster` helpers including Sobel. CODE ONLY, **leaf** on **rigImage**. No UI, no GPU, no OpenCV. Example `example-convolution --smoke-convolution`. |
| **rigVideo** | [rigkid/rigVideo](https://github.com/rigkid/rigVideo) | Video IO - webcam (MF/V4L2), file decode (FFmpeg / Media Foundation), filmstrip / still, ffmpeg CLI trim/extract, page URLs via pinned yt-dlp + qjs copied beside the executable only when the app opts in with `RIGVIDEO_FETCH_TOOLS=ON`. **Leaf.** |
| **rigOpenCV** | [rigkid/rigOpenCV](https://github.com/rigkid/rigOpenCV) | Optional OpenCV Raster bridge (`toMat` / `fromMat`). FetchContent OpenCV 4.10.0 `core`+`imgproc` - does not use a machine / openFrameworks copy. **Leaf.** **Pi / rebuild risk** (first configure compiles OpenCV). |
| **rigShadey** | [rigkid/rigShadey](https://github.com/rigkid/rigShadey) | Luminance height-field `CMesh` from one photograph, plus a difference mesh against the previous frame or a `capture` still. Grid clamped to 320 by 180 so a 1080p bin stays inside 30 fps. **Leaf** on **rigImage**. Example `shadey --smoke-shadey`. |

### Scripting / CAD

| Pack | Remote | Role |
|------|--------|------|
| **rigMarkdown** | [rigkid/rigMarkdown](https://github.com/rigkid/rigMarkdown) | ImGui markdown present - MD4C + imgui_md. Rasters via **rigImage**. Example `markdown --smoke-markdown`. |
| **rigCodeEditor** | [rigkid/rigCodeEditor](https://github.com/rigkid/rigCodeEditor) | Shared ImGui code editor - TextEditorPanel chrome + JetBrains Mono (opt-in for author tools; not for lean Pi installs) |
| **rigAcp** | [rigkid/rigAcp](https://github.com/rigkid/rigAcp) | [ACP](https://agentclientprotocol.com) client - stdio JSON-RPC, `CCode` fs bridge, live `_rigkit.*` ECS tools (opt-in; no UI) |
| **rigAgentty** | [rigkid/rigAgentty](https://github.com/rigkid/rigAgentty) | ACP session panel over **rigAcp** - any agent binary (default [agentty](https://agentty.org/docs/)) + Code Editor sync (opt-in) |
| **rigMcp** | [rigkid/rigMcp](https://github.com/rigkid/rigMcp) | [MCP](https://modelcontextprotocol.io) **server** in the running app - loopback Streamable HTTP with bearer token, tools run on the main thread, co-op hooks (edit scope, revision, confirm), optional `rigMcpBridge` stdio exe. Off until `start()`. No UI. Reverse of **rigAcp** (the app is the server). |
| **rigLlmComponent** | [rigkid/rigLlmComponent](https://github.com/rigkid/rigLlmComponent) | LLM request PODs (`CLlmModel`, `CLlmSession`). DATA ONLY. Speaks `rig.llm.*` (string enums; own codecs). |
| **rigLlm** | [rigkid/rigLlm](https://github.com/rigkid/rigLlm) | Local LLM **trunk**: loopback OpenAI client (streaming, JSON-schema constrained output), `LlmChat` tool loop, built-in ECS tools (list, inspect, confirmed `ecs_set_property`), `ILlmBackend` registry. No ImGui, no engine. Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigLlama** | [rigkid/rigLlama](https://github.com/rigkid/rigLlama) | Local LLM leaf on **rigLlm**: pinned prebuilt `llama-server` from [llama.cpp](https://github.com/ggml-org/llama.cpp) run out of process, GGUF files from the shared `llm` model lane, reports the actual backend and device. CODE / IO, **leaf**. **Pi risk** (CPU only, 1B-3B Q4 GGUF; Hailo does not accelerate GGUF). |
| **rigLlmUi** | [rigkid/rigLlmUi](https://github.com/rigkid/rigLlmUi) | LLM chat dock over **rigLlm**: backend and model pickers, Start / Stop, requested vs actual backend, transcript, Allow / Deny for confirm-gated tools. Panel only (needs **rigImGui**). |
| **rigColibri** | [rigkid/rigColibri](https://github.com/rigkid/rigColibri) | Local [colibri](https://github.com/JustVugg/colibri) chat dock and a `colibri` backend on **rigLlm** - shipped runtime, shared model folder, tool loop shared with **rigLlm** over **rigAcp** `CodeBridge`. No cloud token meter. Desktop LLM lane leaf. **Pi risk** (aarch64 CPU OK; no Hailo HAT accelerates Colibri GGUF; Pi LLM is planned **rigHailoGenAI**). Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigPython** | [rigkid/rigPython](https://github.com/rigkid/rigPython) | Embedded Python host for artist sketches (`eval` when CPython embed found) |
| **rigCadComponent** | [rigkid/rigCadComponent](https://github.com/rigkid/rigCadComponent) | CAD solid / datum PODs (`CCad*`). DATA ONLY. Speaks `rig.cad.*`. Bake and codecs **rigManifold**. Draw **rigCad**. Solve **rigSolveSpace**. |
| **rigManifold** | [rigkid/rigManifold](https://github.com/rigkid/rigManifold) | Manifold CSG to `CMesh` (FetchContent kernel; Pi floor - bake in Setup) |
| **rigCad** | [rigkid/rigCad](https://github.com/rigkid/rigCad) | Live-scripted 3D CAD (`rigcad` sketch module when Python + Manifold available) |
| **rigSolveSpace** | [rigkid/rigSolveSpace](https://github.com/rigkid/rigSolveSpace) | Driving `CCadDimension` to `CTransform`. Point-distance apply always; SolveSpace `slvs` optional FetchContent. Pi: solve on edit. |

### GPU surface / shader trunk

| Pack | Remote | Role |
|------|--------|------|
| **rigRendering** | [rigkid/rigRendering](https://github.com/rigkid/rigRendering) | Backend-agnostic GPU surface / shader / blit trunk: opaque handles, `ParamBuf`, `ShaderSource` (GLSL + reserved SPIR-V), `IGpuBackend`, `SurfacePingPong`, `TextureCache`, `BlendCpu` / `BlendPass`. Zero GL/Vulkan includes. |
| **rigGL** | [rigkid/rigGL](https://github.com/rigkid/rigGL) | OpenGL / GLES2 **leaf** on **rigRendering**. Registers `GlGpuBackend` (FBO, StageRing, format unpack, `blitToScreen`). |
| **rigVulkan** | [rigkid/rigVulkan](https://github.com/rigkid/rigVulkan) | Vulkan 1.2 **leaf** on **rigRendering**. Offscreen SPIR-V `runGeometryPass` when `RIGKIT_HAS_VULKAN`; present today via **rigGL** readback blit. Example `example-vulkan`. |

### Location / VR / splats

| Pack | Remote | Role |
|------|--------|------|
| **rigPlaceComponent** | [rigkid/rigPlaceComponent](https://github.com/rigkid/rigPlaceComponent) | Place PODs (`CAddress` / `CGeo`). DATA ONLY. `rig.place.*` |
| **rigBimComponent** | [rigkid/rigBimComponent](https://github.com/rigkid/rigBimComponent) | BIM floorplan PODs (`CSite` / `CBuilding` / `CStorey` / `CSpace`). DATA ONLY. `rig.bim.*` |
| **rigCommerceComponent** | [rigkid/rigCommerceComponent](https://github.com/rigkid/rigCommerceComponent) | Commerce PODs (`CProduct` / `COrder` / `COrderLine` / ...). DATA ONLY. `rig.commerce.*` |
| **rigVrComponent** | [rigkid/rigVrComponent](https://github.com/rigkid/rigVrComponent) | VR PODs (`CVrHeadset` / `CVrSpace` / ...). DATA ONLY. `rig.vr.*` |
| **rigSensorComponent** | [rigkid/rigSensorComponent](https://github.com/rigkid/rigSensorComponent) | Sensor PODs (depth / LiDAR / IMU / GNSS). DATA ONLY. `rig.sensor.*` |
| **rigSplatComponent** | [rigkid/rigSplatComponent](https://github.com/rigkid/rigSplatComponent) | Gaussian splat PODs. DATA ONLY. |
| **rigOpenXr** | [rigkid/rigOpenXr](https://github.com/rigkid/rigOpenXr) | OpenXR runtime **leaf** on **rigVrComponent** + **rigVulkan**. `find_package(OpenXR)`; `xrCreateInstance` when linked; `available()` false without runtime. Example `example-openxr`. |
| **rigSplat** | [rigkid/rigSplat](https://github.com/rigkid/rigSplat) | ASCII PLY and gzip SPZ (versions 1-3) load + Vulkan/IGpuBackend point present (`SSplatDraw`). Example `example-splat`; full draw smoke via `example-vulkan`. |
| **rigSplatTrain** | [rigkid/rigSplatTrain](https://github.com/rigkid/rigSplatTrain) | Local Gaussian splat train leaf: pinned [Brush](https://github.com/ArthurBrussee/brush) `brush_app` via `rigsplattrain_deploy` to `data/splat/runtime`. `ISplatTrainer` (COLMAP/Nerfstudio to PLY). Example `example-splatTrain`. **Pi risk** (no arm64 pin). |
| **rigFloorplan** | [rigkid/rigFloorplan](https://github.com/rigkid/rigFloorplan) | Floorplan helpers (spaces, walls, estimated vs verified `CCadDimension`, `SFloorplanSolve`). |
| **rigCabinet** | [rigkid/rigCabinet](https://github.com/rigkid/rigCabinet) | Parametric `makeCabinet`, `canOrder` gate, `emitOrderLines` into commerce PODs. |

Teaching apps: [`examples/example-locationVr`](../examples/example-locationVr/) (Pilot App 2), [`packs/rigSplatTrain/examples/example-splatTrain`](../packs/rigSplatTrain/examples/example-splatTrain/) (Brush train smoke).

### Optional renderer

| Pack | Remote | Role |
|------|--------|------|
| **rigBlend2D** | [rigkid/rigBlend2D](https://github.com/rigkid/rigBlend2D) | Blend2D `IRenderer` fulfillment. Presents CPU `BLImage` through **rigRendering** (`Bgra8` + `blitToScreen`) so Pi GLES2 / desktop GL / headless CPU / Vulkan share one path. |

```bash
git clone --recurse-submodules https://github.com/rigkid/rigBlend2D.git packs/rigBlend2D
```

### Fonts

| Pack | Remote | Role |
|------|--------|------|
| **rigTrueType** | [rigkid/rigTrueType](https://github.com/rigkid/rigTrueType) | CPU TTF load / stamp / glyph vertices via stb_truetype. CODE trunk. No ImGui, no GL, no `IRenderer`. Leaves: **rigSvg** (SVG thumbnail text), **rigVectorEditor** (text to outline paths), **rigImTui** (Roboto atlas bake). Not **rigVarFont** (present / FreeType / atlas) and not **rigFont** (UFO). |
| **rigVarFont** | [rigkid/rigVarFont](https://github.com/rigkid/rigVarFont) | Optional VF / FreeType fulfillment of `CText` + `IRenderer` filled text (ImVarFont `varfont_core` + `varfont_gl`). Axis values on POD; Face/atlas in the pack. `CText` present prefers the pack-owned **SlugRenderer** (true Slug dual-ray Bezier evaluation in a shader, curve texture, no atlas; desktop GL 3.3+) with atlas fallback per run. GLES2: Slug unavailable, falls back to CPU FreeType. **HarfBuzz** = optional system lib behind ImVarFont (GPOS / OT features), not a pack. |

`CText` lives in **rigComponent** and speaks `rig.media.text` (`font` is a `CAssetRef` kind font; `axes` / `features` / `useKerning` on the schema). Screen present (**rigVarFont**) and PDF emit (**rigPdfWrite**) both shape through ImVarFont `varfont_core` - same Face / features / kerning path; PDF does not link `varfont_gl` / OpenGL. Chrome labels are a separate present: **rigImGui** applies TTF `kern` pairs on ImGui `RenderText` (atlas = glyph cache). GPOS / live UFO pairs plug in through `Mui::setChromeKernFn` (VarFont `GetGposPairExtraPx`). Editable UFO source is `rig.font.*` (**rigFontComponent** + **rigUfo**; host example **ufomat** / UFOMAT), not `CText`.

| Pack | Remote | Role |
|------|--------|------|
| **rigFontComponent** | [rigkid/rigFontComponent](https://github.com/rigkid/rigFontComponent) | UFO source PODs - `CFontFaceSource` / glyph / kern / axis / cell / ... Data only. |
| **rigUfo** | [rigkid/rigUfo](https://github.com/rigkid/rigUfo) | `.ufo` / `.ufoz` read/write into those PODs; static TTF via fontmake (code / IO) |
| **rigFont** | [rigkid/rigFont](https://github.com/rigkid/rigFont) | Shape / reconstruct over `rig.font.*` source PODs (code). Not **rigVarFont**. |

RigWorks schema catalog: [rigkid/RigWorks](https://github.com/rigkid/RigWorks). Pack map: [docs/contract/port-map.md](contract/port-map.md).

### Mobile / location examples

In-tree shells (desktop `--smoke`); full SDL3 Android / iOS projects stay in product repos. CMake stubs: [`cmake/RigKitMobile.cmake`](../cmake/RigKitMobile.cmake), [`cmake/mobile/RigKitMobileHost.cmake`](../cmake/mobile/RigKitMobileHost.cmake). SDK / runtime download (Vulkan, OpenXR, ARCore, ARKit, NDK, SDL3, Brush `brush_app`): [mobile-vr-sdks.md](mobile-vr-sdks.md).

| Example | Role |
|---------|------|
| **example-mobileHost** | [`examples/example-mobileHost`](../examples/example-mobileHost/) - `rigTouch::injectContacts` pinch smoke on GLFW desktop. |
| **example-locationPhone** | [`examples/example-locationPhone`](../examples/example-locationPhone/) - Pilot App 1: init capture / BLE / touch packs, `location-kitchen.rig` fixture. |
| **example-locationVr** | [`examples/example-locationVr`](../examples/example-locationVr/) - Pilot App 2: Desktop + OpenXR/Vulkan Location Preview (`--smoke` reports availability). |
| **example-splatTrain** | [`packs/rigSplatTrain/examples/example-splatTrain`](../packs/rigSplatTrain/examples/example-splatTrain/) - pinned Brush `brush_app` smoke / `--train` (COLMAP/Nerfstudio to PLY). |

## Related

- Naming and bootstrap: [`packs/README.md`](../packs/README.md)
- Create / use: [packs.md](packs.md), [packs_using.md](packs_using.md)
- Template: [`templates/rigTemplate`](../templates/rigTemplate/)
- Visual pack tree (`.rig` + PDF route): build and run [`examples/example-packTree`](../examples/example-packTree/) (`--smoke-pack-tree`, optional `--no-optional`, `--all-edges`, `--out <dir>`) to emit the multi-page `packs_tree.pdf` and single vertical-scroll `packs_tree_scroll.pdf` (plus `.rig` sources) via **rigGraphLayout** + **rigPdfWrite**
