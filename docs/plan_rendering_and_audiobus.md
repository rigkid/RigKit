# Rendering backend seam and audio bus reorg

Living plan for decoupling GPU rendering infrastructure from OpenGL into a backend-agnostic **`rigRendering`** trunk plus **`rigGL`** leaf (preparing for a future **`rigVulkan`** leaf), moving CPU `RasterIO` into **`rigImage`**, rewiring **`rigBlend2D`** off hardcoded desktop GL 3.3, and moving `AudioBus` / `AudioSpectrum` ownership from **`rigNode`** into **`rigAudio`**.

Related rules: [seams.md](contract/seams.md), [commandments.md](contract/commandments.md), [pi-host.md](contract/pi-host.md), [packs_catalog.md](packs_catalog.md).

## Why this split is Part 1 of Vulkan

Moving OpenGL code into a new folder is not enough to support a second backend. Three things currently lock pixel and compositor packs to OpenGL:

- Raw `unsigned` GL texture and FBO names leak into `PixelDoc`, `LayerGpuCache`, `Blend2DRenderer`, and UI panels. Replacing them with opaque typed handles isolates the backend.
- Raw `fragBodyEs100` / `fragBodyGl330` strings plus `std::function<void(unsigned program)>` callbacks invoke `glUniform*` and `glActiveTexture` directly in callers. Replacing them with `ShaderSource` (GLSL plus reserved SPIR-V spans) and a typed `ParamBag` removes all GL calls from consumers.
- Pixel-domain logic (`PlateCodec`, brush dab stamping, `CPixelLayer` traversal) sits inside `GpuPingPong`. Splitting generic GPU passes from pixel-domain callers keeps `rigRendering` free of pixel dependencies.

Per [Commandment 10](contract/commandments.md), no fake or no-op `rigVulkan` stub ships. `rigVulkan` becomes a real second leaf on `rigRendering` once Vulkan window present (`GLFW_NO_API`, `imgui_impl_vulkan`) and SPIR-V shaders are ready.

## Target pack architecture

Two complementary rendering seams stay distinct:

- **2D vector draw seam (`src/rendering/IRenderer.h`)**: artist primitives (`drawRect`, `beginPath`, `curveTo`, gradients, `ITextBackend`). Fulfilled by host `OpenGLRenderer` and **`rigBlend2D`** (CPU high-quality vector rasterizer).
- **GPU surface, shader, and blit trunk (`rigRendering` + leaves `rigGL`, future `rigVulkan`)**: opaque GPU textures, FBO targets, shader passes (`ParamBag` + `ShaderSource`), staging uploads, 18-mode compositing, and fullscreen present blit. **`rigBlend2D`** presents its CPU `BLImage` through `rigRendering` instead of hardcoding OpenGL 3.3, so it runs on Pi GLES2, desktop GL, future Vulkan, and headless CPU export.

```mermaid
flowchart TD
    IRenderer["src/rendering/IRenderer (2D vector draw seam)"]
    OpenGLRenderer[Host OpenGLRenderer]
    rigBlend2D[rigBlend2D: CPU 2D vector IRenderer]
    rigImage[rigImage: CPU RasterIO + ICC + TIFF]
    rigRendering[rigRendering trunk: IGpuBackend + Opaque Handles + SurfacePingPong + TextureCache + BlendCpu/BlendPass + blitToScreen]
    rigGL[rigGL leaf: GLES2 / GL3.3 backend]
    rigVulkan["rigVulkan (future leaf: Vulkan 1.2 + SPIR-V)"]
    rigPixelFx[rigPixelFx: Effects + PlateGpu + BrushGpu + Layer Stack]
    rigPixel[rigPixel: PixelDoc + SUDE systems]
    rigCompositor[rigCompositor: Vector FBO passes]

    OpenGLRenderer --> IRenderer
    rigBlend2D --> IRenderer
    rigBlend2D --> rigRendering
    rigGL --> rigRendering
    rigVulkan -.-> rigRendering
    rigPixelFx --> rigRendering
    rigPixelFx --> rigImage
    rigPixel --> rigPixelFx
    rigPixel --> rigImage
    rigCompositor -.-> rigRendering
```

```mermaid
flowchart TD
    rigAudioBus[rigAudioBus: AudioBusValues + AudioSpectrum + CvBusValues]
    rigAudio[rigAudio: miniaudio capture + mixer + beat]
    rigScope[rigScope: XY scope layer bus + XyScopeSynth]
    rigNode[rigNode: GraphEval + Picture/Presence/Pose/Tempo bus]
    rigPixelFx[rigPixelFx: FxAudio optional leaf]
    rigPixel[rigPixel: no audio bus dep, optional rigScope]
    rigPixelPlotterUi[rigPixelPlotterUi: UI panels]

    rigAudio --> rigAudioBus
    rigScope --> rigAudio
    rigNode --> rigAudioBus
    rigPixelFx -.-> rigAudioBus
    rigPixelPlotterUi -.-> rigAudioBus
    rigPixel -.-> rigScope
```

## Phase 1: Move `RasterIO` to `rigImage` (Landed)

Pure CPU file I/O with zero rendering-backend coupling.

- [x] Move `packs/rigPixelFx/src/RasterIO.h` and `RasterIO.cpp` into `packs/rigImage/src/RasterFile.{h,cpp}` under `rig::image`:
  - `rasterExtensions()`, `exportRasterExtensions()`, `isRasterImagePath()`
  - `writeRgba()` / `writePng()` (PNG, JPEG, BMP, TIFF plus PNG `iCCP`, JPEG `APP2`, and TIFF ICC tag 34675 embedding)
  - `writeCmykTiff()` (CMYK8 TIFF plus optional ICC)
  - `loadRgba()` over `rig::image` (`rig::pixel::Raster`) with `maxEdge = 0`
- [x] Delete the duplicate vendored `stb` copy in `packs/rigPixelFx/third_party/stb/` and link `rigImage` from `packs/rigPixelFx/CMakeLists.txt`.
- [x] Keep `packs/rigPixelFx/src/RasterIO.{h,cpp}` as a thin `CPixelWorkingRaster` adapter over `rig::image`; update `examples/example-pixelEditor/app.cpp`.
- [x] Split GL texture upload out of `packs/rigImage/src/Image.cpp` into `packs/rigImage/src/ImageGpu.cpp` so CPU-only consumers of `rigImage` have zero GL dependency.

## Phase 2: Create `rigRendering` (trunk) and `rigGL` (leaf) (Landed)

### `packs/rigRendering/` (trunk, zero GL or Vulkan headers)

- [x] Create `packs/rigRendering/` (`pack.json` depends on `rigComponent` for `ecs::BlendMode` / `CRenderBlend`).
- [x] `GpuHandles.h`: strongly typed `TextureHandle`, `TargetHandle`, `ShaderHandle`, `GeometryHandle` (`uint64_t` id + `valid()`), `PixelFormat` (`Rgba8`, `Bgra8`, `Rgb8`, `Bgr8`, `Gray8`, `Depth16`, `Yuy2`, `Nv12`), `TexFilter`, `TextureYOrigin`.
- [x] `ParamBuf.h/.cpp`: typed uniform and sampler parameter table (`setFloat`, `setInt`, `setVec2/3/4`, `setMat4`, `setTexture(name, TextureHandle, slot)`).
- [x] `ShaderSource.h`: `ShaderSource` with `name`, `vertEs100`, `fragEs100`, `vertGl330`, `fragGl330`, reserved `spirvVert` / `spirvFrag` spans for future `rigVulkan`, and `VertexAttrib` layout.
- [x] `IGpuBackend.h` + `GpuBackendRegistry.cpp`: engine-scoped backend seam (`registerGpuBackend`, `gpuBackend`) covering targets, textures, shader cache, fullscreen/geometry/external passes, `blitToScreen`, readback, and `nativeTextureId`.
- [x] `SurfacePingPong.h/.cpp`: backend-agnostic ping-pong target manager, spare size pool, and pass helpers.
- [x] `TextureCache.h/.cpp`: backend-agnostic `(entityId, contentVersion)` texture cache with full and sub-rect upload.
- [x] `BlendCpu.h/.cpp` and `BlendPass.h/.cpp`: single source of truth for the 18 SVG/CSS Compositing-1 `ecs::BlendMode` ops on CPU and GPU.

### `packs/rigGL/` (leaf, GLES2 + GL 3.3 fulfillment)

- [x] Create `packs/rigGL/` (`pack.json` depends on `rigRendering`).
- [x] Implement `GlGpuBackend : public IGpuBackend` in `packs/rigGL/src/` and register in `rigGL::setup()`.
- [x] Keep `src/rendering/` (`IRenderer`, `OpenGLRenderer`) untouched so core rebuilds stay cheap.

## Phase 3: Rewire `rigPixelFx` and `rigPixel` onto `rigRendering` (Trunk Wired; Filter Migration Tracked in Workstream 4)

- [x] Extract `PlateGpu.h` (`packs/rigPixelFx/src/PlateGpu.h`) and `BrushGpu.h` (`packs/rigPixel/src/BrushGpu.h`); wire `Paint.cpp` through `BrushGpu`.
- [x] Refactor `packs/rigPixelFx/src/Composite.cpp` to call `rig::rendering::blendPixel` / `blendLayerCpu` / `sampleMaskLumaOrAlpha`.
- [x] Add `rigImage`, `rigRendering`, and `rigGL` to `examples/example-pixelEditor/app.json`, `examples/example-studio/app.json`, and `packs/rigPixel/examples/example-pixel/app.json`.
- [x] Complete remaining `glUniform*` / raw GL handle migration in `rigPixelFx`, `rigPixel`, `rigPixelUi`, and `rigCompositor` (see Follow-up Workstream 4).

## Phase 4: Rewire `rigBlend2D` onto `rigRendering` (Landed)

- [x] Remove `#include <glad/gl.h>`, `#version 330 core` shaders, `GL_BGRA`, and raw GL handles from `packs/rigBlend2D/Blend2DRenderer.h` and `Blend2DRenderer.cpp`.
- [x] Hold `rig::rendering::TextureHandle m_presentTex`; upload `PixelFormat::Bgra8` and call `backend->blitToScreen(m_presentTex, TextureYOrigin::TopLeft)` from `present()` (invoked by `endFrame()`). Destroy `m_presentTex` in `shutdown()`.
- [x] Keep headless CPU operation (`saveToFile`, `saveToMemory`, `getPixelBuffer()`) working when no GPU backend is registered.
- [x] Clean up `packs/rigBlend2D/rigBlend2D.{h,cpp}`, `pack.json`, and `CMakeLists.txt`:
  - Depend on `rigRendering` instead of hard-linking `rigImGui`; guard optional `StrokeWindow` behind `#if defined(RIGKIT_HAS_RIGIMGUI)` using `rigImGui::mui(engine)`.
  - Fix pack id mismatch (`"rigBlend2d"` to `"rigBlend2D"`) and `[rigBlend2D]` log prefix.
  - Update `packs/rigBlend2D/examples/gradient_demo/app.json` and `app.cpp` to list and initialize `rigGL`.

## Phase 5: Move `AudioBus` / `AudioSpectrum` to `rigAudio` and clean up `rigPixel` (Landed)

- [x] Add zero-miniaudio static target **`rigAudioBus`** inside `packs/rigAudio/CMakeLists.txt`:
  - Move `AudioBusValues`, `AudioSpectrum`, `CvBusValues`, `AudioTempoSnapshot`, and `AudioLiveBus` into `packs/rigAudio/src/AudioBus.{h,cpp}` under namespace `rig::audio`.
  - Bind `rigAudio`'s member `AudioLiveBus` in `rigAudio::init()` and clear/unbind in `rigAudio::cleanup()`.
  - Remove `rigAudio`'s hard dependency on `rigNode` in `packs/rigAudio/pack.json` and `CMakeLists.txt`.
- [x] Update **`rigNode`**:
  - Rename remaining bus header to `NodeLiveBus.{h,cpp}` (`TempoBusValues`, `PictureBusValues`, `PresenceBusValues`, `PoseBusValues`) on `rigNodeBus`.
  - Update `GraphEval.cpp`, `CMakeLists.txt`, `pack.json`, and `tools/node_smoke.cpp` to read `mod.audio`, `mod.note`, `mod.cv`, and fallback tempo from `rigAudioBus`.
- [x] Update **`rigPixelFx`**, **`rigPixel`**, and **`rigPixelUi`**:
  - Switch `packs/rigPixelFx/CMakeLists.txt` and `FxAudio.h` to optional `rigAudioBus` (`RIGKIT_HAS_RIGAUDIOBUS`).
  - Remove unused `rigNodeBus` link from `packs/rigPixel/CMakeLists.txt`; fix `PlotScope.h` comments.
  - Update `packs/rigPixelUi/src/StepUiDraw.cpp` to use `liveAudioSpectrum()` and remove unused `AudioBus.h` includes.

## Follow-up Workstreams

### Workstream 1: Unbreak Sibling Repos

`RigVJ` is already updated to `packs/rigAudio/src/AudioBus.h` and `packs/rigNode/src/NodeLiveBus.h`. Remaining sibling repos:

- [x] **`D:\repos\LeBeut_Bugs`**: updated `app.cpp` to `packs/rigNode/src/NodeLiveBus.h` (and `rigkit::rigImGui::mui(getEngine())`); linked `bin\lebeut-bugs.exe` cleanly.
- [x] **`D:\repos\rigMilk`**: switched `MilkEval.{h,cpp}`, `MilkRenderer.{h,cpp}`, and `SVisualizer.cpp` from `rig::node::*` to `rig::audio::*` (pre-existing `rigMilk` WIP: Milk sources not yet added to `CMakeLists.txt` and `SVisualizer.cpp` hardcut fields moved to `CMilk`).
- [ ] **`D:\repos\RigVJ`** (optional): switch `src/app.cpp` and `src/AppUtil.cpp` from `packs/rigPixelFx/src/RasterIO.h` to `RasterFile.h` where `CPixelWorkingRaster` is not needed.

### Workstream 2: Isolate `rigAudioBus` CMake from `miniaudio`

Avoid compiling `MiniAudioImpl.c` in node-only apps that only link `rigAudioBus`:

- [x] Extract `rigAudioBus` target definition into `packs/rigAudio/AudioBus.cmake` and `include()` it from `packs/rigAudio/CMakeLists.txt` (with full `rigAudio` and `audio_features_smoke` marked `EXCLUDE_FROM_ALL` so nested unlinked deps never build `miniaudio`).
- [x] Include `packs/rigAudio/AudioBus.cmake` from `packs/rigNode/CMakeLists.txt` when `NOT TARGET rigAudioBus` while keeping `rigAudio` in `rigNode/pack.json` for CPM-only fetch resolution.
- [x] Verify `packs/rigNode/examples/nodedata` (`node_smoke`) has 0 `MiniAudioImpl.c` compile commands in `all`/`node_smoke`/`example-nodedata` and `packs/rigAudio/examples/audio` (`audio_features_smoke`) still passes.

### Workstream 3: Harden `rigGL` and `rigBlend2D` for Pi GLES2 and Shutdown Safety

- [x] **Zero-copy BGRA on GLES2**: remove per-frame CPU swap/alloc in `GlGpuBackend::uploadTexture(..., PixelFormat::Bgra8)` by uploading as `GL_RGBA` with a fragment shader `uSwizzleBgra` swizzle in `blitToScreen`.
- [x] **`StageRing` + live video unpack in `GlGpuBackend`**: move 4-slot storage-reusing `StageRing` (prevents `glTexImage2D` orphaning on long-running Pi installs) and `Yuy2` / `Nv12` / `Depth16` / `Gray8` shader unpack into `GlGpuBackend`.
- [x] **Context-safe teardown**: guard `glDelete*` calls in `GlGpuBackend::destroyTexture`, `destroyTarget`, `releaseStage`, and `shutdown` with `ready()` so destructor order between `Blend2DRenderer::shutdown()` and `rigGL::cleanup()` cannot touch a destroyed GL context.
- [ ] **ANGLE + Pi 5 verify**: run desktop `-DRIGKIT_USE_ANGLE=ON` smoke (`example-pixelEditor --smoke`, `gradient_demo`) and Pi 5 arm64 Release verify per [pi-host.md](contract/pi-host.md). *(Blocked on this machine: no ANGLE/`RIGKIT_ANGLE_ROOT`/vcpkg EGL install found; Pi 5 hardware not attached. Design remains GLES2-safe; verify when ANGLE or Pi is available.)*

### Workstream 4: Complete Direct-GL Removal in Pixel and Compositor Packs (Vulkan Prep Part 2)

Incremental slices keeping `example-pixelEditor --smoke` green after each slice:

- [x] **Slice A (`LayerGpuCache` + `BlendPass` deduplication)**: back `packs/rigPixelFx/src/LayerGpuCache.cpp` with `rig::rendering::TextureCache` (Nearest filter, bounds-clamped sub-rect upload) when `rigGL` is registered, register `rigRendering`/`rigGL` in `example-pixelEditor`, `example-studio`, and `example-pixel`, and remove duplicated 18-mode blend shaders from `GpuComposite.cpp` in favor of `rig::rendering::blendFragEs100/Gl330`.
- [x] **Slice B (`GpuPingPong`)**: moved `PlateGpu` (`PlateCodec` packed upload shaders) into `packs/rigPixelFx/src/PlateGpu.{h,cpp}` (owned as `GpuPingPong::m_plate`) and `BrushGpu` (`stampBrush` / `stampTip`) into `packs/rigPixel/src/BrushGpu.{h,cpp}` with `ParamBuf` binding while keeping the aux-FBO + `glCopyTexSubImage2D` path intact; removed public stamp methods from `GpuPingPong`.
- [x] **Slice C (`glUniform*` to `ParamBuf`)**: extended `ParamBuf` (`Mat3`, `FloatArray`, `Vec2/3/4Array`) + `GpuPingPong` `ParamBuf` overloads and migrated all 87 passes across `GpuComposite.cpp` (GL-free), `GpuGenerators.cpp` (13 passes), `GpuDrawFilters.cpp` (12 passes), and `GpuImageFilters.cpp` (60 passes), plus `AsciiFontGpu.cpp` onto `IGpuBackend`. (`IsfShader.cpp` desktop-GLSL host and `ObjGen.cpp` depth-buffered 3D mesh rasterizer intentionally retained; remaining `U_gladGlfw.h` in `GpuDrawFilters`/`GpuImageFilters`/`GpuGenerators` is non-uniform scratch texture/FBO lifecycle only.)
- [x] **Slice D (Opaque handles in `rigPixel` / `rigPixelUi`)**: replaced raw `unsigned` texture handles across `PixelDoc`, `PixelPipeline`, `Paint`, `Selection`, `GpuColourPreview`, `MapOutput`, `MaskPathBake`, `ModelPreviewRenderer`, `example-pixel/app.cpp`, and `rigPixelUi` with `rig::rendering::TextureHandle` (`nativeTextureId()` only at `ImGui::Image` / `PresentImage.h` and `GpuPingPong`/`BrushGpu` bridges).
- [x] **Slice E (`rigImage` + `rigCompositor`)**: added optional `RIGKIT_HAS_RIGRENDERING` `IGpuBackend` upload/update/destroy overloads + context-safe GL teardown in `packs/rigImage` (keeping `"dependencies": []`), fixed a blend-mode ordinal mismatch (modes 6..17) via `ecs::blendModeGlslDefines()`, deduplicated GLES/GL blend shader bodies, and added context-safe GL teardown in `packs/rigCompositor`.
- [x] **Slice F (`Compositor` TargetHandle-only)**: dropped dual-path `PassFbo` (no local `fbo`/`color`/`colorRbo`); bake owns `TargetHandle` via `createTarget` / `resizeTarget` / `resolveTarget` + `pushTarget` / `popTarget`. Apps that composite register **rigGL** (compositor + svgEditor examples + README). GLES MSAA stays in `GlGpuBackend` / `MsaaSupport` (no Pi demotion).
- [x] **Slice G (`GpuPingPong` + `MapOutput` + `ModelPreviewRenderer`)**: ping-pong slot pair is `TargetHandle`-owned (`beginSlot` / `endSlot`); `MapOutput` composite target + slot uploads and `ModelPreviewRenderer` depth FBO go through `IGpuBackend` (no fake `TextureHandle{glId}`). `example-pixelEditor --smoke` and `compositor_smoke` green.

### Workstream 5: Pack Repo Hygiene, Formatting, and Docs Graduation

- [x] Initialize `packs/rigRendering` and `packs/rigGL` as git repos on `main` (`git init -b main`), add template files (`.clang-format`, `.editorconfig`, `.github/workflows/{ci,docs}.yml`, `tools/`), and add minimal teaching demos under `examples/` (`example-rendering`, `example-gl`).
- [x] Run `clang-format` (`--style=file`) on all touched first-party C++ sources across `rigRendering`, `rigGL`, `rigBlend2D`, `rigImage`, `rigCompositor`, `rigPixelFx`, `rigPixel`, and examples.
- [x] Re-run `./tools/check-invariants.sh` and full smoke suite (`example-pixelEditor --smoke`, `example-pixel --smoke`, `example-gradient_demo`, `example-image --smoke-image`, `node_smoke`, `audio_features_smoke`, `compositor_smoke`, `example-rendering`, `example-gl`). Published [rigkid/rigRendering](https://github.com/rigkid/rigRendering) (`4a56f31`) and [rigkid/rigGL](https://github.com/rigkid/rigGL) (`b410d33`) on `main`.

## Pi risk, rebuild-cost risk, and verification

- **Pi risk:** `GlGpuBackend` in `rigGL` preserves GLES2 `#version 100` shaders, row-by-row `glTexSubImage2D` sub-rect upload (no `GL_UNPACK_ROW_LENGTH`), zero-copy BGRA8 shader swizzle on GLES2, and `StageRing` 4-slot storage reuse. Test with `-DRIGKIT_USE_ANGLE=ON` on desktop for GLES parity before Pi hardware verify.
- **Rebuild-cost risk:** `src/` stays untouched, keeping core rebuilds fast. Workstream 2 removes the one-time `miniaudio` compile from node-only apps.
- **Verification gates:**
  - Pass `./tools/check-invariants.sh` (Git Bash on Windows) and `tools/format.sh`.
  - Build and run `example-pixelEditor --smoke`, `packs/rigPixel/examples/example-pixel`, `packs/rigBlend2D/examples/gradient_demo`, `packs/rigImage/examples/image --smoke-image`, `node_smoke`, and `audio_features_smoke`.
  - Keep [packs_catalog.md](packs_catalog.md) and `packs/README.md` in sync.
