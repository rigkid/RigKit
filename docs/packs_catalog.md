# Packs catalog

Known and planned RigKit packs. Operational detail (naming, pinning, examples, CI, scaffold): [`packs/README.md`](../packs/README.md). How to create/use a pack: [packs.md](packs.md), [packs_using.md](packs_using.md).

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
| **rigImGui** | [rigkid/rigImGui](https://github.com/rigkid/rigImGui) | UI fulfillment (`IMui`); host shell; Properties catalog; presents visible `CUiPanel` surfaces; themes/fonts. Standard chrome: Toolbar (`registerToolAction`), Camera View, Host Layers/Scene, `StackListChrome` / `LayerEyeLock` for Layers-style stacks. Chrome labels apply TTF `kern` pairs (GPOS via `Mui::setChromeKernFn` / VarFont). |
| **rigImTui** | [rigkid/rigImTui](https://github.com/rigkid/rigImTui) (local `packs/` until published) | GPU character-grid compositor `IMui` - cell chrome over a live GL present (Player/Viewer ImTui habit). Swap with **rigImGui** via Preferences > Interface (Chrome row) / `--tui` / `--imgui`. Not ggerganov/imtui. |

### 3D / mesh

| Pack | Remote | Role |
|------|--------|------|
| **rigRender3D** | [rigkid/rigRender3D](https://github.com/rigkid/rigRender3D) | GLES mesh present over `CCamera` + `CMesh` |
| **rigVaseRenderer** | [rigkid/rigVaseRenderer](https://github.com/rigkid/rigVaseRenderer) (local `packs/` until published) | VaseR GPU SDF strokes after [VASEr](https://tyt2y3.github.io/vaser-web/) - one quad per segment; GLES2 floor |
| **rigObj** | [rigkid/rigObj](https://github.com/rigkid/rigObj) | Wavefront OBJ / `CMesh` (tinyobjloader) |
| **rigAssimp** | [rigkid/rigAssimp](https://github.com/rigkid/rigAssimp) | Optional Assimp multi-format to `CMesh` (**leaf** - nothing depends on it; not Pi-default) |
| **rigMeshEdit** | [rigkid/rigMeshEdit](https://github.com/rigkid/rigMeshEdit) | ImGuizmo TRS, face pick/paint, extrude; OBJ + `.rig` scene |
| **rigAtlas** | [rigkid/rigAtlas](https://github.com/rigkid/rigAtlas) (local `packs/` until published) | xatlas UV unwrap + chart packing over `CMesh` (writes `texcoords`, splits seam vertices). CPU bake in Setup. **Leaf.** |

### Sim

| Pack | Remote | Role |
|------|--------|------|
| **rigSimComponent** | [rigkid/rigSimComponent](https://github.com/rigkid/rigSimComponent) (local `packs/` until published) | Sim PODs. DATA ONLY. `CRigidbody` speaks `rig.sim.rigidbody`. Cloth, wind, plane, and shape are `x.rigkit.sim.*` |
| **rigPhysics** | [rigkid/rigPhysics](https://github.com/rigkid/rigPhysics) (local `packs/` until published) | Sim step trunk. `ISimBackend` + `SPhysics`. No engine. A leaf registers during setup |
| **rigJolt** | [rigkid/rigJolt](https://github.com/rigkid/rigJolt) (local `packs/` until published) | Jolt Physics leaf. Vendors Jolt, registers `JoltBackend` with **rigPhysics**. **Leaf.** Pi: soft bodies are single-threaded; keep grids small |

Teaching app: `packs/rigJolt/examples/cloth`. Hosts list the leaf; the trunk and data pack come in through `pack.json`.

### Nodes

| Pack | Remote | Role |
|------|--------|------|
| **rigNodeComponent** | [rigkid/rigNodeComponent](https://github.com/rigkid/rigNodeComponent) | Node-graph PODs (`CNodeGraph`) + pure graph helpers - data pack |
| **rigNode** | [rigkid/rigNode](https://github.com/rigkid/rigNode) | Node graph code - evaluation, `SGraphEval`, catalog, live-value buses (`NodeLiveBus`: audio/CV/tempo/picture for `mod.*` nodes - not Mixer FX, not XY scope), `.rig` codecs. Also builds the `rigNodeBus` leaf target (bus TU only, no graph) for consumers that just need live bus values |
| **rigNodeEditor** | [rigkid/rigNodeEditor](https://github.com/rigkid/rigNodeEditor) | ImGui node editor over `CNodeGraph` |

Artist guide: [nodes.md](nodes.md).

### Plot / vector / machine

| Pack | Remote | Role |
|------|--------|------|
| **rigPlotComponent** | [rigkid/rigPlotComponent](https://github.com/rigkid/rigPlotComponent) | Plotter PODs (`CPaths` bags, layers, zones, pen, path-edit selection; commands are `CPath` from **rigComponent**) + per-`MEcs` `PlotFormatRegistry` / `PlotPipelineRegistry` (not ECS systems) |
| **rigColorspace** | [rigkid/rigColorspace](https://github.com/rigkid/rigColorspace) | RGB + CMYK color POD, optional `ink`, paint fill/stroke refs, swatch library |
| **rigCompositor** | [rigkid/rigCompositor](https://github.com/rigkid/rigCompositor) | FBO layer compositor - SVG blend modes + path masks |
| **rigSvg** | [rigkid/rigSvg](https://github.com/rigkid/rigSvg) | SVG import/export / `ParsedPathDoc` / paints. Registers `.svg` on `PlotFormatRegistry` in `setup()` |
| **rigViewWrite** | [rigkid/rigViewWrite](https://github.com/rigkid/rigViewWrite) (local `packs/` until published) | SVG of the focused view framing (`CViewFrame`). Leaf on **rigSvg** + **rigImGui**. G-code emit later. |
| **rigPdfWrite** | [rigkid/rigPdfWrite](https://github.com/rigkid/rigPdfWrite) | PDF emit from `CPage` / paths / text; Separation / overprint / PDF/X. Shapes `CText` via ImVarFont `varfont_core` (+ optional system HarfBuzz). **Leaf.** |
| **rigPdfRead** | [rigkid/rigPdfRead](https://github.com/rigkid/rigPdfRead) (local `packs/` until published) | PDF page boxes and RGBA rasters for an outside file, plus the placed-page POD and PDF import onto sheets (needs rigLayout). **BSD-3-Clause.** Pins [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries) (no in-tree compile). **Pi:** glibc `linux-arm64` / `linux-arm` prebuilt — a device with an older glibc will not load it. |
| **rigIdml** | [rigkid/rigIdml](https://github.com/rigkid/rigIdml) (local `packs/` until published) | InDesign IDML read and write: parse, map to ECS (pages, frames, styles, stories), bake, raster of linked art. Zip via `miniz`. |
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
| **rigPotrace** | [rigkid/rigPotrace](https://github.com/rigkid/rigPotrace) (local `packs/` until published) | Potrace bitmap to vector leaf (`potrace::runPotrace`). Registers `PlotFinderType::Potrace` on `PlotPipelineRegistry`. **GPL-2.0-or-later** - vendors Potrace |
| **rigPlotStamp** | [rigkid/rigPlotStamp](https://github.com/rigkid/rigPlotStamp) (local `packs/` until published) | Stamp grid / ink separation / corners / calibration sheets. Registers onto `StampRegistry` + `stamp::` document helpers. **MIT** |
| **rigTrace** | [rigkid/rigTrace](https://github.com/rigkid/rigTrace) (local `packs/` until published) | Raster to colour-plate stack - one ink per plate, classified `rig.geometry.*` shapes per island (Line first; Expand fills to Rect; Arc / Ring), field / holes / complete-under, then Schneider fit on leftovers. Includes UI-free `buildPreviewScene` for `VectorSceneRenderer`. CODE ONLY. Outline pulls **rigPotrace** (GPL). MIT |
| **rigTraceUi** | [rigkid/rigTraceUi](https://github.com/rigkid/rigTraceUi) (local `packs/` until published) | Trace panel + pan/zoom preview over `compositor::VectorSceneRenderer`. Raster in, `TraceSettings` / `TraceStack` out. Links **rigTrace** + **rigCompositor** (MIT) |
| **rigComposition** | [rigkid/rigComposition](https://github.com/rigkid/rigComposition) (local `packs/` until published) | Image composition read - `CComposition` lines / salient mass / ranked template scores over `rig::pixel::Raster`. DATA + pure helpers, first-party analysis (no OpenCV). **Leaf** |
| **rigPlotProcessors** | [rigkid/rigPlotProcessors](https://github.com/rigkid/rigPlotProcessors) | Prepare pipeline (merge / sort / simplify) + per-layer path effects. Registers onto `PlotPipelineRegistry` |
| **rigPlotGenerators** | [rigkid/rigPlotGenerators](https://github.com/rigkid/rigPlotGenerators) | Path generators (cropmarks / border / grid / shape fill). Registers onto `PlotPipelineRegistry` (stamp corners moved to **rigPlotStamp**) |
| **rigVectorEditor** | [rigkid/rigVectorEditor](https://github.com/rigkid/rigVectorEditor) | UI-free vector editing: `CPathEditSelection`, `PathEditOps`, `PathFitOps`, `PathTools`, `SelectionBounds`, booleans, offset, text outlines, mesh cache |

Integration app: `packs/rigPlotter/examples/plot`. SVG IO pack example: `packs/rigSvg/examples/svg`. DXF IO pack example: `packs/rigDxf/examples/example-dxf`.

### Pixel plotter

| Pack | Remote | Role |
|------|--------|------|
| **rigPixelComponent** | [rigkid/rigPixelComponent](https://github.com/rigkid/rigPixelComponent) | Pixel-plot PODs (source, canvas, effect chain, rasters, `CPixelBrush`). DATA ONLY |
| **rigPainty** | [rigkid/rigPainty](https://github.com/rigkid/rigPainty) (local `packs/` until published) | Painterly ETF / flow-based DoG / Hertzmann canvas SBR + `PaintStrokes` finder leaf (registers `PlotFinderType::PaintStrokes` on `PlotPipelineRegistry`). Optional lindemeier/painty submodule. **MIT** |
| **rigPixelPlotter** | [rigkid/rigPixelPlotter](https://github.com/rigkid/rigPixelPlotter) | PixelDoc pipeline (IMAGE/DRAW, GPU, layers, PNG). Optional leaves when the app links them: **rigPsd** (`RIGKIT_HAS_RIGPSD`), **rigPdfWrite** (`RIGKIT_HAS_RIGPDFWRITE`), **rigObj** (`RIGKIT_HAS_RIGOBJ`), **rigPainty** (`RIGKIT_HAS_RIGPAINTY`, MIT). Pack CI: hero + `example-pixelEditor` `--smoke` |
| **rigPixelPlotterUi** | [rigkid/rigPixelPlotterUi](https://github.com/rigkid/rigPixelPlotterUi) | Kit UI panels (document windows, Canvas, Layers, Brushes, …). `Options::ownShell=false` for hosts that keep their own shell. Optional **rigObj** for Model Preview |
| **rigPsd** | [rigkid/rigPsd](https://github.com/rigkid/rigPsd) | Layered 8-bit RGB/CMYK PSD read/write. Format model only. **Zero-dep leaf.** |
| **rigGenImage** | [rigkid/rigGenImage](https://github.com/rigkid/rigGenImage) (local `packs/` until published) | Image-generation **trunk**: plain `GenImageRequest`, `IGenImageBackend` registry, `GenImageService` job queue, and the built-in Hugging Face backend (FLUX.1-schnell / Kontext-dev / Fill-dev, libcurl HTTPS, token from `HF_TOKEN` env only). No UI. Opt-in; Pi needs libcurl. Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigStableDiffusion** | [rigkid/rigStableDiffusion](https://github.com/rigkid/rigStableDiffusion) (local `packs/` until published) | Local image-generation leaf on **rigGenImage**: pinned prebuilt `sd-cli` from [stable-diffusion.cpp](https://github.com/leejet/stable-diffusion.cpp) run out of process, weights from the shared `diffusion` model lane, reports the actual backend and device. CODE / IO, **leaf**. **Pi risk** (CPU diffusion is minutes per image; no arm64 prebuilt; keep off lean show installs). |

Product app **PixelPlotter** lives out of tree (e.g. next to RigKit), not under `examples/`. See [apps.md](apps.md). Thin host - packs own pipeline + UI.

### FGF / print

| Pack | Remote | Role |
|------|--------|------|
| **rigPrintComponent** | [rigkid/rigPrintComponent](https://github.com/rigkid/rigPrintComponent) (local `packs/` until published) | FGF print PODs (`CPrintMachine` / `Material` / `Process` / `Compression` / `Job` / `Host`). DATA ONLY. Speaks `rig.print.*` |
| **rigSlice** | [rigkid/rigSlice](https://github.com/rigkid/rigSlice) (local `packs/` until published) | GingerSlicer / Orca **CLI** (external process, not vendored) + hot-stack Z compression post-pass + FDM / bead toolpath to `CMesh` + built-in StrandSim. **Leaf. Desktop FGF - Pi risk.** |
| **rigPBD** | [rigkid/rigPBD](https://github.com/rigkid/rigPBD) (local `packs/` until published) | Strand bake leaf over [InteractiveComputerGraphics/PositionBasedDynamics](https://github.com/InteractiveComputerGraphics/PositionBasedDynamics) XPBD. A/B with **rigSlice** StrandSim. Depends on **rigPrintComponent** + **rigSlice** (shared sampler). **Leaf. Desktop FGF - Pi risk.** |
| **rigMoonraker** | [rigkid/rigMoonraker](https://github.com/rigkid/rigMoonraker) (local `packs/` until published) | Moonraker HTTP / WS leaf for Klipper hosts (G1). Upload gcodes, start/pause/cancel, script macros, status. Depends on **rigNet** + **rigPrintComponent**. **Leaf.** |
| **rigWebView** | [rigkid/rigWebView](https://github.com/rigkid/rigWebView) (local `packs/` until published) | OS web-view leaf. Embed a URL in a native parent (WebView2 on Windows; stub elsewhere). Used by FCG-Designer for G1OS (`http://g1os.local/`). No ImGui. **Leaf. Pi: stub until WebKit.** |

Product apps **RigSlicer** (mesh/STEP slice) and **FCG-Designer** (FullControl-style designed paths) live out of tree, not under `examples/`. Drop STEP/mesh; Ginger tessellates STEP. Do not grow **rigAssimp** / **rigGCode** for AP214 or pellet slice.

### Document hosts (Viewer / Player)

| Pack | Remote | Role |
|------|--------|------|
| **rigDocumentShell** | [rigkid/rigDocumentShell](https://github.com/rigkid/rigDocumentShell) (local `packs/` until published) | Document-host chrome (Viewer/Player): File Open `.rig`, skipped keys, Edit Mode defaults, `PagesWindow`. Not load/serialize; not present/play. |

### Audio / music

| Pack | Remote | Role |
|------|--------|------|
| **rigShowComponent** | [rigkid/rigShowComponent](https://github.com/rigkid/rigShowComponent) (local `packs/` until published) | Show deck + analysis PODs (`CVisualizer` / `CAudioAnalysis` / `CPictureAnalysis`). DATA ONLY. Files `rig.visualizer.deck`, `rig.audio.analysis`, and `rig.picture.analysis`. `packs/rigShowComponent/examples/visualizer` plays `.rig` presets. |
| **rigVisionComponent** | [rigkid/rigVisionComponent](https://github.com/rigkid/rigVisionComponent) (local `packs/` until published) | Vision NPU request PODs (`CVisionDevice` / `CVisionModel` / `CVisionDetect` / `CVisionSegment` / `CVisionPose`). DATA ONLY. Speaks `rig.vision.*`. Planned CODE leaves: **rigHailo** (HEF), **rigHailoGenAI** (`hailo-ollama` on Pi 10H). |
| **rigMusicComponent** | [rigkid/rigMusicComponent](https://github.com/rigkid/rigMusicComponent) (local `packs/` until published) | Music clock / transport PODs (`CMusicClock` / `CMusicTransport`). DATA ONLY. Speaks `rig.music.*`. Codecs file from **rigAudio**. |
| **rigAnimComponent** | [rigkid/rigAnimComponent](https://github.com/rigkid/rigAnimComponent) (local `packs/` until published) | Tween / LFO / binding PODs (`CTween` / `CModLfo` / `CModBinding`). DATA ONLY. Advance and codecs are **rigSystems**. `CCurve` stays on **rigComponent**. |
| **rigAudio** | [rigkid/rigAudio](https://github.com/rigkid/rigAudio) | Audio in and out (miniaudio). Capture analysis to node live-value `AudioBus`; playback `Mixer` renders `ISynth` sources, `AudioFile` voices (WAV/FLAC/MP3), `ISendFx` sends; polled `BeatClock` follows `CMusicTransport`. **Trunk** for synth leaves and **rigScope**. |
| **rigScope** | [rigkid/rigScope](https://github.com/rigkid/rigScope) (local `packs/` until published) | XY oscilloscope **leaf** on **rigAudio**: `publishScopeLayer` bag + `XyScopeSynth` (stereo X/Y on the Mixer or a second card). Not the node AudioBus; not Mixer send FX. |
| **rigOpen303** | [rigkid/rigOpen303](https://github.com/rigkid/rigOpen303) (local `packs/` until published) | TB-303 bassline `ISynth` - Open303 DSP (MIT) fetched pinned; accent / slide, normalized params. **Leaf.** |
| **rigDexed** | [rigkid/rigDexed](https://github.com/rigkid/rigDexed) (local `packs/` until published) | Dexed DX7 FM `ISynth` - MSFA + MkI / OPL engines, DX7 `.syx` cartridges. **Leaf. GPL-3.0-or-later.** |
| **rigAudioUi** | [rigkid/rigAudioUi](https://github.com/rigkid/rigAudioUi) | ImGui widgets over **rigAudio**: time rulers, playhead, ClipPool, Sampler (arm/record/stop of the mixer output tap) |
| **rigVolca** | [rigkid/rigVolca](https://github.com/rigkid/rigVolca) (local `packs/` until published) | Korg volca sample / sample2 Syro transfer + MIDI (notes-to-speed, CC, clock). **Leaf** on **rigAudio** + **rigMidi**. Vendors Korg Syro (BSD-3-Clause). Example `SampleManager`. |

Synth packs fulfill `rigkit::audio::ISynth` from **rigAudio**; sequencing stays with the app (beat clock / transport POD). Same leaf-on-trunk shape as I/O: the app lists the synth; **rigAudio** comes in via `pack.json`.

### I/O / show

Folders stay flat. The tree is `pack.json` dependencies: an app lists a **leaf**, the leaf pulls its **trunk**. There is no `rigWan` - LAN vs WAN is routing, not a pack. Name medium / domain / protocol, not geography. Branch rules: [`packs/README.md`](../packs/README.md#branch-trunk-leaf).

**Trunks (medium / domain)**

| Pack | Remote | Role |
|------|--------|------|
| **rigSerial** | [rigkid/rigSerial](https://github.com/rigkid/rigSerial) (local `packs/` until published) | Serial medium - `CSerial` / `rig.io.serial` (`port` / `baud` / `enabled`) + OS port + Serial Monitor `ImGuiPanel`. Example `example-SerialMonitor`. Same shape as **rigOsc** / `COscEndpoint`. Not GRBL, not DMX. GPIO / presence stay out |
| **rigDmx** | [rigkid/rigDmx](https://github.com/rigkid/rigDmx) (local `packs/` until published) | DMX512 universe buffer (`DmxBuffer` host-free core + `rigDmx` `IPack` adapter) + `rig.io.dmx` / `rig.dmx.fixture`. No sockets, no USB. Desktop, Pi, and ESP32 (`library.json`). **Trunk, not a leaf.** |

**Protocol leaves** (one wire format each)

| Pack | Remote | Role |
|------|--------|------|
| **rigOsc** | [rigkid/rigOsc](https://github.com/rigkid/rigOsc) | OSC (UDP, optional TCP, optional multicast) + network identity. Show-bus leaves are registered by the app under `/<appName>/<networkId>/`. `oscHost --smoke-osc`. Sibling of serial / DMX, not a child |
| **rigEspnow** | local `packs/` until published | ESP-NOW peer send. `Endpoint` / `rig.io.espnow`. Action `espnow.send`. Sibling of **rigOsc** / **rigSerial**, not a Wi-Fi child. No window type. The browser page and desktop `presentUiPanels` both draw the `rig.ui.panel` on the entity. Transport compiles when `RIGKIT_ESP_ESPNOW` is set |
| **rigGrbl** | [rigkid/rigGrbl](https://github.com/rigkid/rigGrbl) | GRBL lines. Depends on **rigSerial**. **Leaf.** |
| **rigMoonraker** | [rigkid/rigMoonraker](https://github.com/rigkid/rigMoonraker) (local `packs/` until published) | Moonraker / Klipper. Depends on **rigNet** + **rigPrintComponent**. **Leaf.** Sibling of **rigGrbl**, not a child. |
| **rigSacn** | [rigkid/rigSacn](https://github.com/rigkid/rigSacn) (local `packs/` until published) | sACN / E1.31 TX + RX over UDP (`SacnCodec` + `Sacn` host-free core + `rigSacn` `IPack`). Depends on **rigDmx** + **rigNet**. Own cadence / memcmp. Desktop, Pi, and ESP32 (`library.json`). **Leaf.** |
| **rigEnttec** | [rigkid/rigEnttec](https://github.com/rigkid/rigEnttec) (local `packs/` until published) | Enttec USB PRO. Depends on **rigDmx** + **rigSerial**. Universe 1, stub port, own cadence / memcmp. **Leaf.** |
| **rigNet** | [rigkid/rigNet](https://github.com/rigkid/rigNet) (local `packs/` until published) | Shared IP helpers (`UdpSocket` Winsock / POSIX / ESP32 lwIP, `TcpStream`, `WsClient`). `UdpSocket` + `SocketUtil` build host-free for ESP32 (`library.json`). Trunk for **rigGrbl**, **rigSacn**, and **rigArtnet**. Not LAN scan |
| **rigNetScan** | [rigkid/rigNetScan](https://github.com/rigkid/rigNetScan) (local `packs/` until published) | LAN TCP connect scan - `CNetScan` / `CNetHost` + `IpScannerWindow`. Example `netscan --smoke-netscan` |
| **rigJoystick** | [rigkid/rigJoystick](https://github.com/rigkid/rigJoystick) (local `packs/` until published) | GLFW joystick / gamepad poll - per-frame axes, buttons, press / release edges, normalized gamepad layout. Pi via evdev. **Leaf.** |
| **rigTouch** | [rigkid/rigTouch](https://github.com/rigkid/rigTouch) (local `packs/` until published) | Linux evdev Type-B multi-touch - per-frame `TouchFrame` (contacts + two-finger pan / pinch). **Leaf.** Empty frame on non-Linux. Pi: user needs `input` group. |
| **rigAbletonLink** | [rigkid/rigAbletonLink](https://github.com/rigkid/rigAbletonLink) (local `packs/` until published) | Ableton Link to `CMusicClock` / `CMusicTransport`. **Leaf.** **GPL-2.0-or-later** (Link SDK). |
| **rigScreenCast** | [rigkid/rigScreenCast](https://github.com/rigkid/rigScreenCast) (local `packs/` until published) | Host-window cast **send** + **receive** (RigKit peer; AirPlay RX via hard-linked UxPlay). POD in **rigComponent**. **Leaf / GPLv3** while UxPlay is linked. Never desktop capture. Google Cast RX still follow-on. |
| **rigEthereum** | [rigkid/rigEthereum](https://github.com/rigkid/rigEthereum) (local `packs/` until published) | On-chain art record (`COnChainArt`) + keccak256 / wallet submit intent (existing wallet). **Leaf.** No keys / no broadcast. |

Art-Net is a **planned leaf** on **rigDmx**. Do not stuff it into **rigSacn**.

### Assets

| Pack | Remote | Role |
|------|--------|------|
| **rigAssetLib** | [rigkid/rigAssetLib](https://github.com/rigkid/rigAssetLib) (local `packs/` until published) | Offline asset catalog - ULID, roots, tags, favorites, rename / delete / relink. No UI. **Trunk.** |
| **rigAssetUi** | [rigkid/rigAssetUi](https://github.com/rigkid/rigAssetUi) (local `packs/` until published) | Content browser chrome over **rigAssetLib**. One `AssetBrowser`; the host owns the window. **Leaf.** |

### Persistence

| Pack | Remote | Role |
|------|--------|------|
| **rigSQLite** | [rigkid/rigSQLite](https://github.com/rigkid/rigSQLite) (local `packs/` until published) | SQLite file I/O - amalgamation + `rig::sqlite::Db`. No ORM. Example `sqlite --smoke-sqlite`. Host usage: `examples/calendar`. |

### Raster

| Pack | Remote | Role |
|------|--------|------|
| **rigImage** | [rigkid/rigImage](https://github.com/rigkid/rigImage) (local `packs/` until published) | Raster decode + GLES upload (stb_image). CPU buffer is `rig::pixel::Raster` (`rig.pixel.raster`). Path POD stays `CAssetRef` in **rigComponent**. Example `image --smoke-image`. |
| **rigVideo** | [rigkid/rigVideo](https://github.com/rigkid/rigVideo) (local `packs/` until published) | Video IO - webcam (MF/V4L2), file decode (FFmpeg / Media Foundation), filmstrip / still, ffmpeg CLI trim/extract, page URLs via pinned yt-dlp + qjs copied beside the executable only when the app opts in with `RIGVIDEO_FETCH_TOOLS=ON`. **Leaf.** |
| **rigOpenCV** | [rigkid/rigOpenCV](https://github.com/rigkid/rigOpenCV) (local `packs/` until published) | Optional OpenCV Raster bridge (`toMat` / `fromMat`). FetchContent OpenCV 4.10.0 `core`+`imgproc` - does not use a machine / openFrameworks copy. **Leaf.** **Pi / rebuild risk** (first configure compiles OpenCV). |

### Scripting / CAD

| Pack | Remote | Role |
|------|--------|------|
| **rigMarkdown** | [rigkid/rigMarkdown](https://github.com/rigkid/rigMarkdown) (local `packs/` until published) | ImGui markdown present - MD4C + imgui_md. Rasters via **rigImage**. Example `markdown --smoke-markdown`. |
| **rigCodeEditor** | [rigkid/rigCodeEditor](https://github.com/rigkid/rigCodeEditor) | Shared ImGui code editor - TextEditorPanel chrome + JetBrains Mono (opt-in for author tools; not for lean Pi installs) |
| **rigAcp** | [rigkid/rigAcp](https://github.com/rigkid/rigAcp) | [ACP](https://agentclientprotocol.com) client - stdio JSON-RPC, `CCode` fs bridge, live `_rigkit.*` ECS tools (opt-in; no UI) |
| **rigAgentty** | [rigkid/rigAgentty](https://github.com/rigkid/rigAgentty) | ACP session panel over **rigAcp** - any agent binary (default [agentty](https://agentty.org/docs/)) + Code Editor sync (opt-in) |
| **rigLlmComponent** | [rigkid/rigLlmComponent](https://github.com/rigkid/rigLlmComponent) (local `packs/` until published) | LLM request PODs (`CLlmModel`, `CLlmSession`). DATA ONLY. Speaks `rig.llm.*` (string enums; own codecs). |
| **rigLlm** | [rigkid/rigLlm](https://github.com/rigkid/rigLlm) (local `packs/` until published) | Local LLM **trunk**: loopback OpenAI client (streaming, JSON-schema constrained output), `LlmChat` tool loop, built-in ECS tools (list, inspect, confirmed `ecs_set_property`), `ILlmBackend` registry. No ImGui, no engine. Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigLlama** | [rigkid/rigLlama](https://github.com/rigkid/rigLlama) (local `packs/` until published) | Local LLM leaf on **rigLlm**: pinned prebuilt `llama-server` from [llama.cpp](https://github.com/ggml-org/llama.cpp) run out of process, GGUF files from the shared `llm` model lane, reports the actual backend and device. CODE / IO, **leaf**. **Pi risk** (CPU only, 1B-3B Q4 GGUF; Hailo does not accelerate GGUF). |
| **rigLlmUi** | [rigkid/rigLlmUi](https://github.com/rigkid/rigLlmUi) (local `packs/` until published) | LLM chat dock over **rigLlm**: backend and model pickers, Start / Stop, requested vs actual backend, transcript, Allow / Deny for confirm-gated tools. Panel only (needs **rigImGui**). |
| **rigColibri** | [rigkid/rigColibri](https://github.com/rigkid/rigColibri) (local `packs/` until published) | Local [colibri](https://github.com/JustVugg/colibri) chat dock and a `colibri` backend on **rigLlm** - shipped runtime, shared model folder, tool loop shared with **rigLlm** over **rigAcp** `CodeBridge`. No cloud token meter. Desktop LLM lane leaf. **Pi risk** (aarch64 CPU OK; no Hailo HAT accelerates Colibri GGUF; Pi LLM is planned **rigHailoGenAI**). Architecture: [ai-lanes.md](contract/ai-lanes.md). |
| **rigPython** | [rigkid/rigPython](https://github.com/rigkid/rigPython) | Embedded Python host for artist sketches (`eval` when CPython embed found) |
| **rigCadComponent** | [rigkid/rigCadComponent](https://github.com/rigkid/rigCadComponent) (local `packs/` until published) | CAD solid / datum PODs (`CCad*`). DATA ONLY. Speaks `rig.cad.*`. Bake and codecs **rigManifold**. Draw **rigCad**. Solve **rigSolveSpace**. |
| **rigManifold** | [rigkid/rigManifold](https://github.com/rigkid/rigManifold) | Manifold CSG to `CMesh` (FetchContent kernel; Pi floor - bake in Setup) |
| **rigCad** | [rigkid/rigCad](https://github.com/rigkid/rigCad) | Live-scripted 3D CAD (`rigcad` sketch module when Python + Manifold available) |
| **rigSolveSpace** | [rigkid/rigSolveSpace](https://github.com/rigkid/rigSolveSpace) (local `packs/` until published) | Driving `CCadDimension` to `CTransform`. Point-distance apply always; SolveSpace `slvs` optional FetchContent. Pi: solve on edit. |

### Optional renderer

| Pack | Remote | Role |
|------|--------|------|
| **rigBlend2D** | [rigkid/rigBlend2D](https://github.com/rigkid/rigBlend2D) | Blend2D `IRenderer` fulfillment (in-org / CPM; `blend2d` + `asmjit` as submodules) |

```bash
git clone --recurse-submodules https://github.com/rigkid/rigBlend2D.git packs/rigBlend2D
```

### Fonts

| Pack | Remote | Role |
|------|--------|------|
| **rigTrueType** | [rigkid/rigTrueType](https://github.com/rigkid/rigTrueType) (local `packs/` until published) | CPU TTF load / stamp / glyph vertices via stb_truetype. CODE trunk. No ImGui, no GL, no `IRenderer`. Leaves: **rigSvg** (SVG thumbnail text), **rigVectorEditor** (text to outline paths), **rigImTui** (Roboto atlas bake). Not **rigVarFont** (present / FreeType / atlas) and not **rigFont** (UFO). |
| **rigVarFont** | [rigkid/rigVarFont](https://github.com/rigkid/rigVarFont) | Optional VF / FreeType fulfillment of `CText` + `IRenderer` filled text (ImVarFont `varfont_core` + `varfont_gl`). Axis values on POD; Face/atlas in the pack. `CText` present prefers the pack-owned **SlugRenderer** (true Slug dual-ray Bezier evaluation in a shader, curve texture, no atlas; desktop GL 3.3+) with atlas fallback per run. GLES2: Slug unavailable, falls back to CPU FreeType. **HarfBuzz** = optional system lib behind ImVarFont (GPOS / OT features), not a pack. |

`CText` lives in **rigComponent** and speaks `rig.media.text` (`font` is a `CAssetRef` kind font; `axes` / `features` / `useKerning` on the schema). Screen present (**rigVarFont**) and PDF emit (**rigPdfWrite**) both shape through ImVarFont `varfont_core` - same Face / features / kerning path; PDF does not link `varfont_gl` / OpenGL. Chrome labels are a separate present: **rigImGui** applies TTF `kern` pairs on ImGui `RenderText` (atlas = glyph cache). GPOS / live UFO pairs plug in through `Mui::setChromeKernFn` (VarFont `GetGposPairExtraPx`). Editable UFO source is `rig.font.*` (**rigFontComponent** + **rigUfo**; host example **ufomat** / UFOMAT), not `CText`.

| Pack | Remote | Role |
|------|--------|------|
| **rigFontComponent** | local `packs/rigFontComponent` until published | UFO source PODs - `CFontFaceSource` / glyph / kern / axis / cell / ... Data only. |
| **rigUfo** | local `packs/rigUfo` until published | `.ufo` / `.ufoz` read/write into those PODs; static TTF via fontmake (code / IO) |
| **rigFont** | local `packs/rigFont` until published | Shape / reconstruct over `rig.font.*` source PODs (code). Not **rigVarFont**. |

## Planned

Not remotes yet. Scaffold only when the seam is real - survey Known first; prefer growing an existing pack.

| Idea | Notes |
|------|--------|
| **JSON UI sections** | Portable panel map (layout + widget ids + bindings to ECS / `sProp` paths) consumed by `IMui` fulfillments. Host windows stay in **rigImGui**; domain chrome in `*Ui` / `*Editor`. No per-window `rigWin*` packs. Share a tool = ship data (entity meaning + UI JSON), not C++ panels. |
| **ImTui as chrome** | User face: ImGui / **ImTui** in Interface Chrome (not a color scheme). Mechanism stays an `IMui` / present swap (or later ImGui to cells), not `ImGuiStyle`. Folding it into the theme list ships after **rigImTui** coverage is real. |
| **Node anim / channels** | Broader timeline/channel products - grow **rigNodeComponent** / **rigNodeEditor** (or a thin companion) when product need is clear |
| **rigFontUi** | Font view / glyph edit / text view on **rigImGui** |
| **rigLedComponent** | UV map / LED sample PODs - Pi install path |
| **rigArtnet** | Art-Net UDP. Depends on **rigDmx**. Add `rig.io.artnet` when the pack is real; do not stuff it into sACN |
| **rigNet** interface helpers | Optional later: move NetScan `startup` / parse helpers onto **rigNet**. Stream clients already live there |
| **Blend2D demos** | Examples beyond the **rigBlend2D** pack itself - not a new pack id |
| **rigLayoutUi** | Master / style Kit panels on **rigImGui** - after **rigLayout** compose is real. Spreads view already lives on **rigDocumentShell** `PagesWindow` |
| **rig.book.*** | Remaining book metadata (`identifier` / `title` / `contribution` / `cover` / `subject`) composes on the document entity. `CBookBinding` and `CBookPublication` live in **rigLayoutComponent**. Spine maths are **rigLayout** `computedSpine`. |

RigWorks schema catalog: [rigkid/RigWorks](https://github.com/rigkid/RigWorks). Pack map: [docs/contract/port-map.md](contract/port-map.md).

## Related

- Naming and bootstrap: [`packs/README.md`](../packs/README.md)
- Create / use: [packs.md](packs.md), [packs_using.md](packs_using.md)
- Template: [`templates/rigTemplate`](../templates/rigTemplate/)
