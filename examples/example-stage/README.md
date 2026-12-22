# example-stage

Stage dresses a 3D scene and plays it. The editor executable is `example-stage`. The play executable is `example-stage-play` (same scene and scripts, no editor packs linked).

## What you see

A lit stage: a checkered ground, a double-sided PBR cloth, an orange metal ball that drops, a green triangle imported from glTF (base color, roughness, checker texture), a multi-material glTF prop (`data/meshes/prop-multi.gltf`), a 5x5 metallic/roughness PBR sphere grid, and a blue sphere spawned by `data/play.py` on the first update. Click any 3D object in the viewport to select it (gizmo + Properties + Materials browser panel to assign PBR presets and tweak shade/tonemap/exposure/bloom). Drag to orbit, Shift/middle-drag to pan, scroll wheel or Ctrl+-/= to zoom, and press Space to drop a new physics sphere.

`CRenderMaterial` is shaded by **rigRender3D**: Cook-Torrance GGX PBR, Split-Sum specular + L2 SH diffuse IBL from `data/env/sky.hdr` (with skybox), albedo / normal / metallic-roughness / occlusion / emissive maps, clearcoat and IOR, multi-light attenuation, Vogel-disk PCF directional shadows, blurred half-resolution SSAO, and a linear `RGBA16F` MSAA HDR post stack (Kawase bloom + AgX / Neutral / ACES / None tonemap). Banded shade and Bayer dither remain fields on `CLight` for entities without a material.

`--present` opens the window for a few frames and exits non-zero if the surface shader fails to compile or an albedo / HDRI path is missing.

**rigJolt** builds `CSimShape::Box` too; this example only spawns spheres. For jointed bodies see `examples/example-joints`.

## Open a Rig document (Blender phase 1)

Blender exports a `.rig` (see [docs/blender-load.md](../../docs/blender-load.md)). Stage opens it with Contract import and presents through **rigRender3D**:

```bash
./examples/example-stage/build/bin/example-stage --open=data/scenes/basic-scene.rig
./examples/example-stage/build/bin/example-stage --open=data/scenes/basic-scene.rig --smoke
./examples/example-stage/build/bin/example-stage --open=data/scenes/point-light.rig --smoke
./examples/example-stage/build/bin/example-stage --open=data/scenes/textured/scene.rig --smoke
./examples/example-stage/build/bin/example-stage --open=data/scenes/skinned-flag.rig --smoke
./examples/example-stage/build/bin/example-stage --open=data/scenes/hdri/scene.rig --smoke
./examples/example-stage/build/bin/example-stage --open=data/scenes/spot-light.rig --smoke
```

`--open` skips the feature physics scene and uses `openPackage` (`.rig` or `.rigz`). Relative paths resolve next to the exe, under `data/`, or under `data/scenes/`. Open smoke checks mesh + material, active camera, one kept light (directional preferred), instances, hide flags, albedo files (textured also round-trips a temp `.rigz`), skinned clip playback, HDRI package paths, and spot lights.

## Build

```bash
cmake -S examples/example-stage -B examples/example-stage/build
cmake --build examples/example-stage/build --target example-stage
cmake --build examples/example-stage/build --target example-stage-play
cmake --build examples/example-stage/build --target example-stage-tests
ctest --test-dir examples/example-stage/build --output-on-failure
```

```bash
./examples/example-stage/build/bin/example-stage
./examples/example-stage/build/bin/example-stage --play
./examples/example-stage/build/bin/example-stage-play
./examples/example-stage/build/bin/example-stage --smoke
./examples/example-stage/build/bin/example-stage --open=data/scenes/basic-cube.rig --smoke
./examples/example-stage/build/bin/example-stage-play --present
```

`--play` on the editor executable skips editor chrome. `example-stage-play` is the build that does not link **rigImGui** or **rigMeshEdit**.

`--smoke` without `--open` is headless over the feature scene: physics + `data/play.py`. CPython Development.Embed has to be found at configure time or that smoke fails. `example-stage-tests` does not need Python or a GPU. It covers prefab spawn, destroy, and the pose guard.

First configure compiles Jolt and Assimp. That is heavy. Later edits stay in this folder.

## Packs

| Pack | Role |
|------|------|
| **rigComponent** / **rigSystems** | Transform, camera, light, mesh, hierarchy |
| **rigProject** / **rigProjectComponent** | `.rig` Contract import (`--open`) |
| **rigRender3D** | GLES mesh present |
| **rigSimComponent** / **rigPhysics** / **rigJolt** | World, plane, sphere, cloth |
| **rigAssimp** | glTF (and the other formats that build enables) into `CMesh` |
| **rigPython** | `stage` module, `update(dt)` from `CStageScript` |
| **rigMeshEdit** / **rigImGui** | Editor only. Gizmo on the selected prop |

`CStagePrefab` and `CStageScript` live in this example. They are app data until a second host needs them.

## Pi

The present is the Pi GLES path. Jolt here is one small cloth (8 by 5) plus two spheres; soft bodies are single-threaded. **rigAssimp** is not the Pi-default mesh path. Embedded CPython is desktop-first and stays off when the embed is missing.

## Agent

Edit `data/play.py` and `data/meshes/`. Recipes are `CStagePrefab` entities (`name`, `radius`, `mass`, color). Run `--smoke` after a script change. Guidelines: [AGENTS.md](AGENTS.md).
