# Plan: Unified View Textures, Generalized Viewer, and NodeEditor Texture Routing

Every view in RigKit — 3D perspective cameras, orthographic views, 2D canvases,
pixel documents, particle renders, video/webcam feeds, and Node Graph outputs —
publishes a backend-agnostic `TextureHandle` under its ECS entity id.

One Generalized Viewer displays any view entity with data-driven interaction,
and `rigNode` / `rigNodeEditor` route live view textures through GPU FX passes
and bind them straight onto materials, particle emitters, compositors, or
Viewer panels.

## Design Decisions

1. **Data first (`CViewTarget` POD in `rigComponent`).**
   `CViewTarget` holds plain fields only (`enabled`, `width`, `height`,
   `samples`, `depth`, `hdr`, `autoResize`, `alwaysRender`, `clearColor`,
   `layerMask`). Zero GPU handles, zero UI types. `.rig` extension key:
   `rig.render.view_target` (promoted in RigWorks alongside the `texture` pin datatype).
2. **One unified render path (including the primary view).**
   Every active view renders into a `CViewTarget` FBO through
   `SViewTargetPresent` (`rigRendering`).
   - In Author mode, the main viewport is a Generalized Viewer showing the
     active view's published `TextureHandle` (dockable, splittable, multi-view).
   - In Show mode (`--show`, no ImGui), `SViewTargetPresent` blits the primary
     view texture to the swapchain with one fullscreen quad (`IGpuBackend::blitToScreen`).
   - Result: even the primary camera is immediately sampleable by the Node
     Editor, materials, particle emitters, screenshots, and `rigCast` with zero
     opt-in ceremony.
   - **Pi 5 cost:** 1080p `RGBA8` single-sample FBO is 8.3 MB of 4-8 GB unified
     RAM; one fullscreen blit is ~0.3 ms (~3% of Pi 5 bandwidth). Only views
     currently displayed or referenced render each frame (demand-gated).
3. **`rigNode` depends directly on `rigRendering` (no extra pack, no manual flag).**
   `rigRendering` only links `rigkit` + `rigComponent` — zero OpenGL, zero
   Vulkan, zero ImGui, zero external deps. Headless tests (`node_smoke`) still
   build and pass with no GPU backend (`gpuBackend() == nullptr` cleanly skips
   GPU `tex.*` passes), while every rendering app automatically gets full
   NodeEditor texture routing and GPU FX nodes out of the box.
4. **No scene rendering or private FBOs in `rigImGui`.**
   `rigImGui` reads `ViewTextureRegistry` and presents via `PresentImage.h`
   (`addImagePresent`, honoring `TextureYOrigin`). It never allocates GL FBOs
   or calls `SMeshPresent3D` directly.

---

## Architecture Layers

### Layer 1: POD Data (`rigComponent`, `rig3D`)
- `packs/rigComponent/src/CViewTarget.h`: `CViewTarget` POD + `GetProperties()`.
- Registered as `"ViewTarget"` in `rigComponent::setup()`.
- `packs/rig3D/src/SceneSerializers.cpp`: `rig.render.view_target` `.rig` codec.
- Existing consumer entity references stay unchanged:
  - `CRenderMaterial::albedoMap` / `emissiveMap` (`rigComponent`)
  - `CParticleEmitter::spriteAsset` (`rigParticles`)
  - `CNodeGraph` `view.texture` / `ref.texture` nodes (`rigNode`)

### Layer 2: View Registries & Render Trunk (`rigRendering`, `rigGL`)
All per-engine instanced (keyed by `RigKitEngine*`, zero process-wide live scene
statics):
- `ViewTextureRegistry`:
  - Publishes `PublishedViewTexture { TextureHandle color; TextureHandle depth; int width; int height; TextureYOrigin origin; uint64_t frameStamp; }` per `entt::entity` (plus optional named slot).
  - Demand tracking: `markViewDemanded(entity, frameStamp)` so unreferenced
    offscreen cameras do not burn Pi GPU cycles.
  - `resolveEntityTexture(ecs, engine, entity)` checks `ViewTextureRegistry`
    first, then falls back to `CAssetRef` / asset texture cache.
- `ViewPassRegistry`:
  - Render packs register typed draw passes `(MEcs&, entt::entity viewEntity, const ViewRenderCtx&)` with priority order (e.g. 3D meshes before transparent particles, 2D overlays after).
  - Packs that already own a target (`rigCompositor`, `rigPixel`, `rigBlend2D`,
    `rigVideo`) simply call `publishViewTexture(...)` without re-rendering.
- `SViewTargetPresent` (SUDE `Draw` system in `rigRendering`):
  - Allocates / resizes `TargetHandle` via `IGpuBackend::createTarget` / `resizeTarget` for each demanded `CViewTarget` entity.
  - Guards feedback cycles via a per-frame `currentlyRendering` set so a camera
    looking at a surface showing its own texture reads the previous frame's
    resolved color cleanly.
  - Runs `pushTarget` > clear > matching `ViewPassRegistry` passes > `popTarget`
    > `resolveTarget` > publishes `targetColor` (and `targetDepth`) into
    `ViewTextureRegistry`.
  - Optional primary swapchain blit for `--show` / no-docking apps.

### Layer 3: Generalized Viewer (`rigImGui`)
- Unifies `ViewportWindow`, `CameraViewWindow`, and `OrthoViewWindow` into one
  Generalized Viewer (`ViewportWindow` upgraded + multi-instance `View > New
  Viewer` support; `CameraViewWindow` and `OrthoViewWindow` become thin
  entity-creator / preset shims with zero private FBOs).
- Header toolbar:
  - Entity picker combo listing every view entity (`CCamera`, `COrthoView`,
    `CCanvas`, `CViewTarget`, `CNodeGraph` with `tex.out`, or any entry in
    `ViewTextureRegistry`) plus `Follow Active`.
  - Mode-specific controls inferred from the attached entity's components:
    - **3D (`CCamera` + `COrbitDrive`):** LMB orbit, MMB/Shift+LMB pan, wheel
      dolly, Fit / Top / Front / Right / Iso, Shade (`Solid` / `Wireframe` /
      `Sketch`), optional `Gizmo3D` + picking + `View > Viewport Overlays`.
    - **Ortho (`COrthoView`):** 2D pan/zoom, face badge, Fit, publishes `CViewFrame`.
    - **2D / Texture (`CCanvas`, `CNodeGraph`, `CViewTarget`):** 2D pan/zoom,
      optional rulers + grid + checkerboard alpha, 1:1 / Fit.
- Presents via `addImagePresent(dl, texId, min, max, origin)` (`PresentImage.h`)
  so GL `BottomLeft` and `TopLeft` textures are always upright.
- Auto-resizes `CViewTarget::width/height` (clamped to backend max / Pi cap)
  when `autoResize` is true.

### Layer 4: NodeEditor & `rigNode` Texture Routing
- `rigNodeComponent`:
  - Recognize `"texture"` in `pinsCompatible()` (exact match or wildcard only;
    never coerces to/from `float`).
  - Add `"texture"` to group interface `kPortTypeLabels` (`graph.input` /
    `graph.output`).
- `rigNode` (links `rigRendering` directly):
  - `EvalResult::pinTexture` maps `pinKey(nodeId, pinId)` to
    `PublishedViewTexture`.
  - Source node: `view.texture` (`entity` param > outputs `"texture"` from
    `ViewTextureRegistry` / `CAssetRef`).
  - GPU FX nodes (single-source `.glsl` files in `packs/rigNode/data/shaders/rigNode/`,
    validated by `tools/check-shaders.sh` for ES 1.00 + GL 3.30):
    - `tex.blend` (uses `rigRendering`'s `BlendPass` + `opacity` pin)
    - `tex.levels` (`brightness`, `contrast`, `saturation`, `gamma`, `invert`)
    - `tex.blur` (separable 2-pass blur, `radius` pin)
    - `tex.transform` (`scale`, `rotate`, `offset`, `tile`)
    - `tex.feedback` (ping-pong previous-frame mix, `decay` pin)
    - `tex.shader` (loads any `.glsl` pass via `ShaderLibrary`)
  - Sink nodes:
    - `tex.out`: publishes input texture into `ViewTextureRegistry` under the
      graph entity id so any Generalized Viewer, material, or emitter can use it.
    - `ref.texture`: binds input texture onto a target entity slot
      (`albedoMap`, `emissiveMap`, `spriteAsset`, or Viewer target).
- `rigNodeEditor`:
  - Distinct cyan/teal pin color for `"texture"` pins.
  - Live inline thumbnail preview inside texture-producing nodes via
    `addImagePresent`.
  - Drag-and-drop any view entity (`CCamera`, `CViewTarget`, `CCanvas`,
    `CNodeGraph`) from `SceneWindow` onto the Node Editor canvas to spawn a
    wired `view.texture` node.
  - Context menu / double-click `Open in Viewer` on any texture node.
  - Full audit of `NodeEditorWindow`, `NodeEditorCanvas`, `NodeInspector`,
    `PatchBayWindow`, Groups, and `.rig` round-trip.

### Layer 5: Camera Controls & Pack Alignment
- `rigSystems/src/OrbitNav.cpp`: clear `orbit.enabled = false` on drag start
  (matching wheel zoom) so auto-turntable presets never fight manual orbit;
  add shared `orbitViewportInput(...)` helper removing duplicated mouse/wheel
  boilerplate from examples.
- `rigImGui/src/SceneWindow.cpp`: default `+ Add > Camera` creates a camera
  entity with `CTransform` + `CCamera` + `COrbitDrive` + `CViewTarget`.
- Pack consumers aligned to `ViewTextureRegistry`:
  - `rigRender3D`: register 3D mesh pass in `ViewPassRegistry`; resolve
    `CRenderMaterial::albedoMap` / `emissiveMap` via `resolveEntityTexture`.
  - `rigParticles`: register particle pass in `ViewPassRegistry`; resolve
    `CParticleEmitter::spriteAsset` via `resolveEntityTexture` (removes
    `example-blossom`'s private `m_modelFbo` workaround).
  - `rigCompositor`, `rigPixel`, `rigBlend2D`, `rigSystems`: publish existing
    target `TextureHandle`s to `ViewTextureRegistry`.

---

## Phased Execution & Gates

- **Phase 1 — Data & Trunk (`rigComponent`, `rig3D`, `rigRendering`):**
  - Add `CViewTarget` POD + registration + `rig.render.view_target` codec (and promote `rig.render.view_target` + `texture` pin datatype in RigWorks).
  - Add `ViewTextureRegistry`, `ViewPassRegistry`, `SViewTargetPresent`, and
    `resolveEntityTexture` in `rigRendering`.
  - Gate: `rigComponent`, `rig3D`, `rigRendering`, and existing examples build
    cleanly; `tools/check-invariants.sh` passes.
- **Phase 2 — Producers, Consumers & Camera Controls (`rigSystems`, `rigRender3D`, `rigParticles`, `rigGL`):**
  - Fix `OrbitNav.cpp` drag handoff + add shared `orbitViewportInput`.
  - Register `rigRender3D` and `rigParticles` passes in `ViewPassRegistry`.
  - Wire `CRenderMaterial` maps and `CParticleEmitter::spriteAsset` to read
    `ViewTextureRegistry` first.
  - Remove `example-blossom`'s private `m_modelFbo` workaround.
  - Gate: `example-particles`, `example-blossom`, `particles_smoke` build & run
    cleanly.
- **Phase 3 — Generalized Viewer (`rigImGui`):**
  - Upgrade `ViewportWindow` into the Generalized Viewer reading
    `ViewTextureRegistry` via `PresentImage.h` with source picker, 3D/Ortho/2D
    modes, multi-viewer menu, and auto-resize.
  - Collapse `CameraViewWindow` / `OrthoViewWindow` private FBOs onto the
    Generalized Viewer; add `+ Add > Camera` to `SceneWindow`.
  - Gate: `rigImGui` has zero GL FBOs / `SMeshPresent3D` calls; multiple views
    (Persp + Top + Particle Texture) display upright simultaneously.
- **Phase 4 — NodeEditor & `rigNode` Texture Routing (`rigNodeComponent`, `rigNode`, `rigNodeEditor`):**
  - Add `"texture"` pin type + `EvalResult::pinTexture` + `view.texture` /
    `tex.*` (`.glsl` shaders in `data/shaders/rigNode/`) / `tex.out` /
    `ref.texture`.
  - Add NodeEditor pin styling, live node thumbnails, Scene-to-Node drag-drop,
    `Open in Viewer`, and audit PatchBay + NodeEditor end-to-end.
  - Gate: `node_smoke` passes; `tools/check-shaders.sh` passes ES 1.00 + GL 3.30;
    live demo routes Camera > `tex.levels`/`tex.blend` (LFO-modulated) >
    Generalized Viewer + Particle Emitter / Material.
- **Phase 5 — Remaining Pack Alignment & Pi/ANGLE Verification:**
  - [x] Publish `rigCompositor` bake color and `rigPixel` present textures into
    `ViewTextureRegistry`.
  - [x] `OrthoViewWindow` and `CameraViewWindow` read `ViewTextureRegistry` first.
  - [x] `example-blossom` model FBO uses `IGpuBackend::TargetHandle` and publishes
    under `m_modelEntity` (particles resolve `spriteAsset` through the registry).
  - [x] `example-compositor`, `example-particles`, `example-blossom`,
    `example-pixel`, `node_smoke`, and `particles_smoke` built and ran on desktop.
  - `rigSystems` / `SCanvas` still presents a host `Canvas` (`GLuint`). `Canvas`
    does not expose a `TextureHandle`, so it is not published. `rigBlend2D`
    uploads a `TextureHandle` for window blit only; there is no view entity to
    publish under.
  - ANGLE GLES2 desktop (`-DRIGKIT_USE_ANGLE=ON`) and Raspberry Pi 5 arm64
    build/run were not run in this session.
  - `tools/check-shaders.sh`: `packs/rigNode/data/shaders/rigNode/tex_*.frag.glsl`
    stay in the 361 passing files. Remaining failures are unrelated `rigVulkan`
    WIP. `tools/check-invariants.sh` reports no issues in the Phase 5 files;
    remaining failures are unrelated WIP in `docs/mobile-vr-sdks.md`,
    `docs/TODO.md`, `docs/packs_catalog.md`, `packs/rigSplat*`.
