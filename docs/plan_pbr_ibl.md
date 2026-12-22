# PBR and IBL Rendering Plan

Living plan for physically-based rendering (PBR), Split-Sum Image-Based Lighting (IBL), HDR post-processing, and full glTF/Blender material fidelity on top of **`rigRendering`** + **`rigGL`** + **`rigRender3D`**, while preserving **Raspberry Pi 5** as the product floor and cheap incremental rebuilds.

Related rules: [commandments.md](contract/commandments.md), [seams.md](contract/seams.md), [pi-host.md](contract/pi-host.md), [packs_catalog.md](packs_catalog.md), [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md), [plan_shaders.md](plan_shaders.md), [blender-load.md](blender-load.md).

## Current baseline and gap audit

`rigRendering` + `rigGL` and `rigRender3D` (`SMeshPresent3D` + `SurfacePass`) already provide a first-generation PBR foundation:

- Cook-Torrance GGX direct lighting for one active `CLight`.
- Albedo texture sampling, scalar `metallic` / `roughness` / `emissive`.
- L2 spherical harmonics diffuse irradiance from lat-long `.hdr`.
- Directional 3x3 PCF shadow map and half-resolution SSAO when depth textures exist.
- Inline ACES tone mapping into an 8-bit framebuffer.

Gaps that hold visual quality back:

| Area | Current state | Impact |
|------|---------------|--------|
| Specular IBL | Diffuse L2 SH sampled along `reflect(-V, N)` with no roughness mip / BRDF LUT | Metals look matte; rough dielectrics get bright grazing rims |
| Normals / tangents | `SurfacePass` rebuilds flat face normals; ignores `CMesh::normals`; no tangent space | Faceted shading; no normal maps |
| Geometry upload | Rebuild + `GL_DYNAMIC_DRAW` up to 3x per frame | Pi CPU/GPU churn |
| Material maps | Only `albedoMap` + scalars | No normal / MR / AO / emissive maps, alpha, double-sided |
| Lighting | First enabled `CLight` only | No key/fill/rim |
| HDR / post | 8-bit target, no bloom, noisy SSAO | Clipped highlights, no emissive glow |
| Asset import | `rigAssimp` drops normals/tangents, collapses multi-material, skips embedded textures | Standard glTF PBR assets lose detail |

## Target architecture

Data stays POD in **`rigComponent`** (RigWorks `rig.render.*`). Generic GPU seams stay in **`rigRendering`** + **`rigGL`**. 3D PBR / IBL / shadows / SSAO / HDR post live in **`rigRender3D`**. Host `src/` stays thin.

```mermaid
flowchart TD
    subgraph dataLayer [Data: rigComponent + RigWorks POD]
        CMesh["CMesh (+ tangents)"]
        CMat["CRenderMaterial (maps, alpha, clearcoat)"]
        CEnv["CRenderEnvironment (hdri, skybox, exposure, tonemap)"]
        CLight["CLight (multi-light + shadow bias)"]
    end
    subgraph ioLayer [IO]
        rigImage[rigImage]
        rigAssimp[rigAssimp]
        codecs[rigSystems / rigProject codecs]
    end
    subgraph gpuLayer [GPU trunk / leaf]
        rigRendering[rigRendering]
        rigGL[rigGL]
    end
    subgraph render3D [rigRender3D]
        IblBaker[IblBaker]
        ShadowPass[ShadowPass]
        SsaoPass[SsaoPass]
        SurfacePass[SurfacePass]
        SkyboxPass[SkyboxPass]
        PostPass[PostPass]
    end
    dataLayer --> render3D
    ioLayer --> dataLayer
    render3D --> rigRendering
    rigGL --> rigRendering
```

## Key decision: Pi 5 GLES 3.0 vs strict GLES 2.0

Probe for **GLES 3.0** first on ARM/Pi 5; fall back to GLES 2.0. Expose capability via `IGpuBackend::caps()` (`GpuCaps`) so `rigRender3D` avoids `#ifdef` sprawl.

| Feature | Tier 1 (GL 3.3 / GLES 3.0+) | Tier 0 (GLES 2.0 fallback) |
|---------|-----------------------------|----------------------------|
| Specular IBL | `RGBA16F` cubemap + `textureLod` | RGBM 2D octahedral roughness atlas |
| BRDF LUT | `RG16F` | Packed `RGBA8` |
| Scene target | `RGBA16F` (+ MSAA) | `RGBA8` LDR + in-shader tonemap |
| Specular AA | `dFdx` / `dFdy` | Off when derivatives unavailable |

## Phased checklist

### Phase 1: Data layer first (`rigComponent`, schemas, serializers, import)

- [x] **`CMesh`**: optional `tangents` (`vec4` xyz + handedness `w`); property + stamp count; `MeshFaces::compactUnused` + spatial-frame convert preserve them.
- [x] **`CRenderMaterial`**: `normalMap`, `metallicRoughnessMap`, `occlusionMap`, `emissiveMap`; `normalScale`, `occlusionStrength`, `emissiveStrength`, `alpha`, `alphaMode` (`Opaque`/`Mask`/`Blend`), `alphaCutoff`, `doubleSided`; reserve `ior`, `clearcoat`, `clearcoatRoughness`.
- [x] **`CRenderEnvironment`**: `rotation`, `showBackground`, `backgroundBlur`, `backgroundIntensity`, `exposure`, `toneMap` (`AgX`/`Aces`/`Neutral`/`None`), `bloom`, `bloomIntensity`, `bloomThreshold`.
- [x] **`CLight`**: `castShadow`, `shadowBias`, `shadowNormalBias`.
- [x] Update `rig3D` `SceneSerializers` (+ multi-map pending remap); ContractImport stays codec-driven.
- [x] Sync optional fields in RigWorks `rig.render.*` / `rig.geometry.mesh` schemas (`npm run gen`).
- [x] Done when: existing `example-stage --smoke` / Contract round-trips keep working.

### Phase 2: Extend `rigRendering` + `rigGL` for 3D / HDR / retained geometry

- [x] `GpuCaps`, float/sRGB/depth formats, wrap/mipmap/cubemap textures.
- [x] `TargetDesc` (float color, sampleable depth, MSAA resolve).
- [x] Fulfill `GeometryHandle` + multi-draw `DrawState`.
- [x] Optional Pi 5 GLES 3.0 probe in `RigKitEngine.cpp` (ES 3.0 then ES 2.0 fallback).
- [x] HDR decode caps: `rigkit::image::iblHdrMaxEdge()` = 1024 (Pi) / 2048 (desktop) for skybox + prefilter.

### Phase 3: Externalize `rigRender3D` shaders + fix geometry fundamentals

- [x] Move inline shaders to `data/shaders/rigRender3D/*` via `ShaderLibrary` (dual ES/GL330 files; Gate J allowlist cleared).
- [x] Honor `CMesh::normals` + inverse-transpose `uNormalMatrix` (surface + Lambert mesh); tangents packed in POD, generate-on-demand still open.
- [x] Retained mesh GPU cache (stop 3x/frame upload) via `SurfaceMeshCache` (entity + stamp, mirrors `SMeshPresent3D`).
- [x] Split `SurfacePass.cpp` into `SurfaceGl` / `SurfaceMeshCache` / `IblBaker` / `ShadowPass` / `SsaoPass` (thin orchestrator). `PostPass` deferred to Phase 6 HDR (no empty stub).

### Phase 4: Split-Sum specular IBL + skybox

- [x] Per-fragment L2 SH diffuse; apply environment `rotation`.
- [x] Prefiltered specular env (CPU bake once per HDRI: float cubemap desktop / RGBM cubemap GLES; 128 edge, mip chain). Octahedral RGBM atlas still open as a tighter Tier 0 option.
- [x] BRDF LUT + Fdez-Aguera multi-scatter energy compensation.
- [x] Skybox pass (`showBackground` / `backgroundBlur` / `backgroundIntensity`; tonemap into 8-bit present until Phase 6 HDR).

### Phase 5: Material maps, multi-light, specular AA, shadows

- [x] Sample normal / MR / occlusion / emissive maps; alpha modes; double-sided (tangents packed or generated from UVs).
- [x] Up to 8 lights with physical (glTF-style) attenuation.
- [x] Specular AA (derivative Toksvig); AABB-fitted directional shadow + Vogel-disk PCF.
- [x] `ior` + clearcoat lobe (direct + specular IBL).

### Phase 6: Linear HDR post stack

- [x] `RGBA16F` scene target when half-float FBOs work (else LDR path) + MSAA resolve (`4x` desktop, `2x` Pi/GLES via `MsaaSupport`, automatic single-sample fallback).
- [x] Separable AO blur; Kawase bloom; AgX / Neutral / ACES / None tonemap + dither (`CRenderEnvironment`).

### Phase 7: Asset pipeline + verification

- [x] `rigAssimp`: normals, tangents, multi-material children (`CGroup` + parts), full PBR map paths, embedded `*N` extract to `.rigkit-assimp/`.
- [x] `example-stage`: orbit camera + GLFW/ImGui nav; PBR metal/roughness sphere grid; `prop-multi.gltf` fixture; `--smoke` / `--present` / `--open` smoke checks `COrbitDrive`.
- [x] Blender add-on (`docs/contract/RigWorks/tools/blender-addon`) exports full Principled PBR material fields (`albedoMap`, `normalMap`/`normalScale`, `metallicRoughnessMap`, `occlusionMap`/`occlusionStrength`, `emissiveStrength`/`emissiveMap`, `alpha`/`alphaMode`/`alphaCutoff`, `doubleSided`, `ior`, `clearcoat`/`clearcoatRoughness`) and vertex `tangents`; verified with `test_core.py`, Blender 5.2 `smoke_test.py`, `rig-validate --strict`, and `example-stage-tests`.

## Pi / rebuild / verify

- IBL bake is once-per-HDRI; per-frame cost is two texture fetches + SH.
- Cap Pi: HDR decode 1024, prefilter 128^2, shadow 1024, bloom 4 levels, MSAA 2x or specular AA.
- Rebuild: POD headers in `rigComponent`; no hot `src/` header growth; shaders become external files in Phase 3.
- Gates: `./tools/check-invariants.sh`, `./tools/check-shaders.sh`, `example-stage --smoke` / `--present`, ANGLE + Pi 5 Release when hardware is available.
