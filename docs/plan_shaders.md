# Shaders Architecture Plan

Living plan for separate shader files, single-source GLES2/GL 3.3 authoring, hot reload, Raspberry Pi LEDshows portability, and RigVJ multi-folder shader libraries across RigKit.

Related rules: [commandments.md](contract/commandments.md), [seams.md](contract/seams.md), [pi-host.md](contract/pi-host.md), [packs_catalog.md](packs_catalog.md), [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md).

## Goals

- Keep shaders in separate `.glsl` / `.frag` / `.vert` / `.fs` / `.vs` files, never giant inline C++ string literals.
- Keep rebuilds cheap: editing a shader triggers zero C++ recompilation and supports dev hot reload with last-good fallback.
- Support **Raspberry Pi 5 (GLES2)** as the floor for both **LEDshows** and **RigVJ** portable shows, while clearly tagging desktop-only GL 3.3+ artist shaders.
- Support multi-folder external shader banks (such as `RigVJ-Content` or personal LED show libraries) without build-time copying, indexed via **rigAssetLib**.
- Keep a clean path to offline SPIR-V compilation (`ShaderSource::spirvVert` / `spirvFrag`) for the **rigVulkan** leaf (pack exists; both Vulkan GLSL and the portable shaders are baked; the runtime pass path is open).

## Two-tier shader ownership

```mermaid
flowchart TD
    subgraph tier1 [Tier 1: Engine and Pack Shaders]
        PackFiles["packs/<pack>/data/shaders/<pack>/*.glsl"]
        Deploy["CMake POST_BUILD -> <exeDir>/data/shaders/<pack>/"]
        DevRoots["Optional RIGKIT_SHADER_DEV_ROOTS (live edit)"]
    end

    subgraph tier2 [Tier 2: Artist and Show Shaders]
        AppBank["<app>/data/shaders, data/isf, data/shadertoy"]
        ExtBanks["External banks (RigVJ-Content, user folders)"]
        CCodePod["ECS CCode + CAssetRef / .rigz bundle"]
        AssetLib["rigAssetLib::Catalog (ULID, tags, Pi-safe badge)"]
    end

    Loader["rigRendering::ShaderLibrary (#include, prelude stitch, mtime)"]
    Backend["IGpuBackend::compile / invalidateShader (last-good fallback)"]
    GL["rigGL (GLES2 #version 100 / Desktop GL 3.30)"]
    VK["rigVulkan (leaf; Vulkan GLSL baked to SPIR-V)"]

    PackFiles --> Deploy --> Loader
    DevRoots -.-> Loader
    AppBank --> AssetLib --> Loader
    ExtBanks --> AssetLib
    CCodePod --> Loader
    Loader --> Backend
    Backend --> GL
    Backend -.-> VK
```

- **Tier 1 (Engine / Pack shaders):** blit, video unpack, 18-mode blend, built-in `rigPixelFx` filters/generators, `rigRender3D` lit mesh, `rigVaseRenderer`, `rigCompositor`. Source lives in `packs/<pack>/data/shaders/<pack>/...` and deploys automatically via `add_rigkit_application` into `<exeDir>/data/shaders/<pack>/...`. Host `src/rendering/OpenGLRenderer.cpp` keeps its tiny 2D primitive fallback inline so core `src/` has zero runtime file I/O failure modes.
- **Tier 2 (Artist / Show shaders):** RigVJ ISF (`.fs`/`.vs`), Shadertoy (`.glsl`/`.frag`/`.toy`), LEDshow visualizers, and `glEditor` sketches. Indexed in-place by **rigAssetLib**, live-edited through `CCode`, and bundled into `.rigz` on show export so a show authored on desktop runs standalone on a Raspberry Pi.

No new `MShader` host manager. Loading, `#include` resolution, prelude stitching, and mtime polling live in **`rigRendering::ShaderLibrary`**; program caching and last-good fallback live in **`IGpuBackend` / `rigGL`**; library indexing lives in **`rigAssetLib`**.

## Canonical folder layout

### Pack-namespaced runtime shaders

Every pack that ships GPU passes uses its own subfolder under `data/shaders/<pack>/` so `add_rigkit_application` can merge every loaded pack's `data/` into `<exeDir>/data/` with zero filename collisions:

```text
packs/
  rigRendering/data/shaders/rigRendering/
    common/
      fullscreen.vert.glsl
      blend_modes.glsl
    blend.frag.glsl
  rigGL/data/shaders/rigGL/
    blit.frag.glsl
    unpack_yuy2.frag.glsl
    unpack_nv12.frag.glsl
    unpack_depth16.frag.glsl
    unpack_gray8.frag.glsl
  rigPixelFx/data/shaders/rigPixelFx/
    common/
      isf_prelude.vert
      isf_prelude.frag
      isf_prelude.es.vert
      isf_prelude.es.frag
      isf_common.glsl
      sdf_common.glsl
    image/
      blur.frag.glsl
    draw/
      pixelate.frag.glsl
    gen/
      plasma.frag.glsl
      dual_osc.frag.glsl
  rigRender3D/data/shaders/rigRender3D/
    mesh.vert.glsl
    mesh.frag.glsl
    line.vert.glsl
    line.frag.glsl
    surface.vert.glsl
    surface.frag.glsl
```

### Single-source portable GLSL and dialect overrides

Default to one portable body file (`<id>.frag.glsl`, optional `<id>.vert.glsl`) with `#include "..."` support and automatic ES 1.00 / GL 3.30 prelude stitching:

- **Fullscreen prelude (`ShaderPrelude::Fullscreen`):** supplies `vUv`, `uTex`, `RIG_GLES` (`1` on ES 1.00, `0` on GL 3.30), `RIG_OUT_COLOR` (`gl_FragColor` / `FragColor`), and `rigSample(tex, uv)` / `texture2D(tex, uv)`.
- **Raw prelude (`ShaderPrelude::Raw`):** supplies `#version`, `precision mediump float` (ES), `RIG_GLES`, `RIG_IN` (`attribute`/`varying` on ES, `in` on GL 3.30), `RIG_OUT` (`varying` on ES, `out` on GL 3.30), `RIG_OUT_COLOR`, and `rigSample` / `texture2D` for geometry or custom-IO passes.
- **Pre-versioned files:** any file whose first non-whitespace line starts with `#version` is left untouched (zero double-`#version` errors).
- **Explicit dialect overrides:** `<id>.es.frag` + `<id>.gl330.frag` (or `<id>.frag` alongside `<id>.es.frag` for compatibility with existing filter pairs) take precedence when ES 1.00 and GL 3.30 genuinely diverge.
- **Line mapping:** `#line 1` is emitted before the shader body so driver errors report accurate file line numbers.

## LEDshows track (Raspberry Pi 5 + GLES2 floor)

- **Unlock ISF and Shadertoy on GLES2:** remove the compile-time `RIGKIT_GLES` disable in `IsfShader.cpp`, add ES 1.00 preludes (`isf_prelude.es.vert`, `isf_prelude.es.frag`, `shadertoy_prelude.es.frag`), and run passes through `IGpuBackend` so Pi GLES2, desktop ANGLE, and desktop GL share one path.
- **Portability profile (`portable` vs `desktop`):** scan and tag shaders in `rigAssetLib` metadata:
  - `portable` (Pi + Desktop): GLES2-clean, RGBA8 single-pass or persistent ping-pong, constant loop bounds, bounded ALU cost. Safe for LEDshows and Pi installs.
  - `desktop` (GL 3.3+): uses GLSL 130+ / 330+ features (`texelFetch`, integer bitwise ops, derivatives without extension). Runs in desktop RigVJ; warned before deploying to a Pi LEDshow.
- **Shared show uniform contract:** `TIME` / `iTime`, `TIMEDELTA`, `FRAMEINDEX`, `RENDERSIZE` / `iResolution`, `uBeat`, `uBpm`, `uPhase`, `uAudio` (spectrum/waveform texture from **rigAudioBus**), and named ISF inputs driven by `CModLfo` / `CModBinding` / `rig.ui.panel` / OSC / DMX.
- **LED sampling loop:** render shader to a compact `TargetHandle` (e.g. 64x64 to 256x256) in `rigRendering`, optional LED gamma/brightness/dither pass, `downloadTarget`, sample `rig.led.uv_map`, emit via `rigSacn` / `rigDmx` / `rigSerial` in `Draw()`.
- **Show-mode Pi safety:** hot-reload polling is opt-in (author/dev only, never spinning in `--show` / Release). Pre-warm cue shaders during `Setup()` or cue load so live cue transitions never stutter.

## RigVJ track (live coding and multi-folder libraries)

- **Ordered search paths:** persist shader bank roots in `MSettings` (`Preferences > Shaders`): shipped `<exeDir>/data/{isf,shadertoy}`, external banks (`RigVJ-Content/data/{isf,shadertoy}`), and user/show folders.
- **`rigAssetLib::Catalog` integration:** replace single `defaultIsfLibraryDir()` with `scanIsfLibrary(dirs)` feeding `Catalog` roots with ULIDs, tags, favorites, category filters, and `portable` / `desktop` badges.
- **Live coding + external editors:** in-app `CCode` live buffers and external editor saves on disk both flow through `ShaderLibrary` + `IGpuBackend::invalidateShader` with last-good program fallback.
- **`.rigz` show export:** bundle referenced shader files and imported images/LUTs into `.rigz` so shows move cleanly from desktop RigVJ to a Pi player.

## Phased checklist

### Phase 1: `rigRendering` `ShaderLibrary` + `rigGL` invalidation and last-good fallback (Landed)

- [x] Add `packs/rigRendering/src/ShaderLibrary.{h,cpp}` (search roots, `RIGKIT_SHADER_DEV_ROOTS`, `#include` expansion with cycle guard and transitive mtime tracking, single-body portable ES100/GL330 prelude stitching, `.es.frag` / `.gl330.frag` override precedence, `loadPass`, `fromCode`, `pollModified`, `reloadModified`, engine-scoped `shaderLibrary(RigKitEngine*)`).
- [x] Extend `IGpuBackend` (`packs/rigRendering/src/IGpuBackend.h`) with `invalidateShader(const std::string& name)` and `lastShaderError(const std::string& name) const`.
- [x] Implement dirty-flag recompilation and last-good program fallback in `GlGpuBackend` (`packs/rigGL/src/GlGpuBackend.{h,cpp}`), capturing compiler/linker diagnostics per shader name.
- [x] Convert `packs/rigRendering/examples/example-rendering` from inline strings to separate `data/shaders/example-rendering/triangle.{vert,frag}.glsl` files and add `--smoke` covering `#include`, prelude stitching, override precedence, live reload, and broken-shader last-good fallback.

### Phase 2: Namespace pack shaders and deduplicate `rigPixelFx`

- [x] Extract `rigRendering` (`BlendPass`) into `packs/rigRendering/data/shaders/rigRendering/{blend.frag.glsl,common/blend_modes.glsl}` and `rigGL` (`fullscreen`, `blit`, `unpack_yuy2`, `unpack_nv12`, `unpack_depth16`) into `packs/rigGL/data/shaders/rigGL/*.glsl`.
- [x] Move `packs/rigPixelFx/data/shaders/*` to `packs/rigPixelFx/data/shaders/rigPixelFx/*`.
- [x] Delete the three duplicated static shader asset caches in `GpuImageFilters.cpp`, `GpuGenerators.cpp`, and `IsfShader.cpp`; route them through `rigkit::rendering::ShaderLibrary`.
- [x] Collapse 49 identical `*.frag` + `*.es.frag` pairs in `rigPixelFx/data/shaders/rigPixelFx/image/` plus `plasma` and `dual_osc` into single `*.frag.glsl` files (keeping explicit `.es.frag` / `.gl330.frag` pairs for `dither` and `image_grid_offset`).
- [x] Extract `GpuComposite` CMYK blend into `packs/rigPixelFx/data/shaders/rigPixelFx/composite/cmyk_blend.frag.glsl`.
- [x] Extract `GpuGenerators` static procedural bodies (`waveform_xy`, `raster_bars`, `color_osc`, `dots`, `stripes`, `checkerboard`, `lissajous`) and `PlateGpu` (5 codecs + shared `rgb565.glsl`) into `data/shaders/rigPixelFx/{gen,plate}/`.
- [x] Extract remaining inline shaders in `rigPixelFx` (`GpuDrawFilters`, `GpuGenerators` `cells`/`lights`/`gradient` + `Shape3d` via `ShaderLibrary::fromCode`, `GpuImageFilters` `height3d`/`towers` via `ShaderLibrary::fromCode`, `GpuPingPong` blit + video unpackers, `Hyperdim`, `ObjGen`) into `data/shaders/rigPixelFx/` (pack cleared from Gate J allowlist).

### Phase 3: Pi GLES2 ISF/Shadertoy and LEDshows profile

- [x] Enable ISF and Shadertoy on `RIGKIT_GLES` in `packs/rigPixelFx/src/IsfShader.cpp` with ES 1.00 preludes (`isf_quad.es.vert`, `isf_prelude.es.vert`, `isf_prelude.es.frag`) and explicit `aPos`/`aUv` attribute bindings.
- [x] Classify scanned artist shaders as `ShaderPortability::Portable` (GLES2-safe) vs `ShaderPortability::DesktopOnly` (GL 3.3+) and persist in `.library-index.json` v2.
- [x] Bind standard LEDshow / RigVJ clock and audio uniforms (`uBeat`, `uBpm`, `uPhase`, `uAudioLevel`, `uBass`, `uMid`, `uTreble`, `uOnset`) in `IsfShader.cpp` via `FxAudio` / `rigAudioBus`.
- [x] Add a headless LEDshow smoke in `example-rendering --smoke` (`led_pulse.frag.glsl` to 64x64 `TargetHandle` to `downloadTarget` + virtual `uv_map` strip sample).

### Phase 4: Multi-folder shader library and RigVJ integration

- [x] Add multi-folder `scanIsfLibrary(const std::vector<std::string>& dirs)` overload and `isfSearchPaths` / `isfCompanionFiles` helpers in `IsfShader.h/.cpp` with canonical path deduplication.
- [x] Persist ordered shader search paths in `MSettings` (`rigRendering.shaders` / `Preferences > Shaders`), bump `shaderSearchPathsEpoch` on live edits, and wire extra search roots + `pi-portable` / `desktop-only` portability tags into `RigVJ` `rigAssetLib::Catalog`.
- [x] Wire RigVJ `.rigz` shader bundling on show export (`ShowFile.cpp` via `rigProject::writeRigz` / `openPackage` with `.vs` and `IMPORTED` companion bundling, plus `rigProject::collectLinkedAssets` shader collection into `data/shaders/`).

### Phase 5: Migrate remaining pack inline shaders

- [x] Move `rigPixel` (`GpuColourPreview`: `soft_proof_lut`, `cmyk_preview_lut`; `MaskPathBake`: `color_select_mask`, `mask_feather`; `BrushGpu`: `brush_dab`, `brush_tip`, `common/stamp_straight`; `MapOutput`: `map_output`; `ModelPreviewRenderer`: `model_preview`) into `packs/rigPixel/data/shaders/rigPixel/*.glsl` (pack cleared from Gate J allowlist).
- [x] Move `rigRendering` (`SurfacePingPong` `surface.blit`) into `packs/rigRendering/data/shaders/rigRendering/blit.frag.glsl` (pack cleared from Gate J allowlist).
- [x] Move `rigParticles` (`ParticleStepShader.h`, `ParticlePresentShader.h`) into single-source portable `packs/rigParticles/data/shaders/rigParticles/*.glsl` loaded through `rigRendering::ShaderLibrary`.
- [x] Move `packs/rigRender3D/src/shaders/*.h` (`MeshShader`, `LineShader`, `SurfaceShader`, `BlitShader`) into `packs/rigRender3D/data/shaders/rigRender3D/*` (pack cleared from Gate J allowlist).
- [x] Move `rigPixelFx` remaining inline shaders (`GpuDrawFilters`, `GpuGenerators`, `GpuImageFilters`, `GpuPingPong`, `Hyperdim`, `ObjGen`) into `packs/rigPixelFx/data/shaders/rigPixelFx/` (pack cleared from Gate J allowlist).
- [x] Move remaining pack inline shaders (`rigCompositor`, `rigVaseRenderer`, `rigPlotter`, `rigPlotFinders`, `rigVarFont`, `rigScreenCast`, `rigImTui`) into each pack's `data/shaders/<pack>/` and delete the `tools/check-invariants.sh` Gate J legacy allowlist (zero inline pack shaders left).
- [x] Keep `src/rendering/OpenGLRenderer.cpp` inline as the thin, self-contained core 2D fallback.

### Phase 6: CI validation, optional `rigShaders` asset pack, and future SPIR-V

- [x] Add `tools/check-shaders.sh` (`glslangValidator` ES 1.00 + GL 3.30 gate) wired into `.github/workflows/ci.yml` checking every pack shader for both ES 1.00 and GL 3.30.
- [x] Add `tools/check-invariants.sh` Gate J blocking inline GLSL strings (`#version` / `R"GLSL(`) in `packs/*/src/` with zero legacy allowlist entries.
- [ ] When multiple hosts share artist shaders, split first-party ISF/Shadertoy/LED starter banks out of `rigPixelFx/data/isf/` into a thin asset-only **`rigShaders`** pack.
- [x] Add offline GLSL to SPIR-V compilation in CMake populating `ShaderSource::spirvVert` / `spirvFrag` for **rigVulkan** (`RIGKIT_HAS_VULKAN` path). A pack calls `rigkit_register_spirv(<pack> SHADER_DIR ...)` once (rigVulkan does); `add_rigkit_application` bakes every registered `#version 4xx` Vulkan GLSL file of every linked pack with `glslangValidator -V` and deploys the `.spv` at the same path as the pack's `data/`. The `.spv` committed next to the `.glsl` is the fallback when glslang is missing. `tools/check-shaders.sh` validates those files with `-V`. See [`cmake/RigKitSpirv.cmake`](../cmake/RigKitSpirv.cmake).
- [x] Bake the portable ES 1.00 / GL 3.30 shaders (no `#version`, `RIG_IN` prelude) for Vulkan too, with [`tools/rigshaderc.py`](../tools/rigshaderc.py). It rewrites each program to Vulkan GLSL 450 (all loose uniforms of the vert+frag pair become one std140 block at set 0 binding 0, samplers take bindings 1.., `RIG_IN`/`RIG_OUT` get locations, a lone fullscreen fragment gets a generated vertex shader), compiles with `glslangValidator -V`, validates with `spirv-val` when present, and writes `<id>.vert.spv`, `<id>.frag.spv` and `<id>.vk.json` (uniform names, types, std140 offsets, sampler bindings, attribute and varying locations). Offsets are checked against glslang reflection. Any app that links **rigVulkan** gets every linked pack's portable shaders baked and deployed (`rigkit_bake_portable_spirv`); `tools/check-shaders.sh` bakes all 128 programs and runs `tools/test_rigshaderc.py`. `ShaderLibrary` loads the `.spv` through the existing sibling-file rule, and `example-vulkan --smoke` builds shader modules from two of them on the device.
- [ ] Use the baked programs at runtime: a `VulkanBackend` pass path that reads `<id>.vk.json` to set uniforms by name (today `runLegacyPass` is a stub and its `setUniforms(program)` callback is GL-only). There is no Y flip to decide: baked shaders keep GL clip math and `vUv` semantics, so a pass moves rows in memory order exactly as in GL, and orientation is the existing `rigkit::TextureYOrigin` metadata (RigWorks mesh UV rule for imports). What remains is for `VulkanBackend` to report the right `TextureYOrigin` for its targets and honor `yOrigin` in `blitToScreen` (currently `(void)yOrigin`). `gl_FragCoord` (used by `rigCompositor/blend`, `rigPixel/brush_*`, `rigPixelFx/image/*`) stays correct for the same reason: with a positive-height viewport, window row 0 is clip y = -1 in both APIs. A backend must not flip the viewport to "fix" orientation. `extraDefines` variants are runtime text and are not baked.

## Pi risk and rebuild-cost notes

- **Rebuild cost:** zero changes to core `src/` headers. `ShaderLibrary` compiles inside `packs/rigRendering`. Editing `.glsl` files triggers zero C++ rebuilds.
- **Pi risk:** GLES2 `#version 100` compatibility must be verified via desktop ANGLE (`-DRIGKIT_USE_ANGLE=ON`) before Raspberry Pi 5 hardware verify. Keep dev hot-reload polling disabled in `--show` / Release builds.
