# Examples Directory

The `examples/` directory holds in-repo **example apps** built on RigKit. Product apps that are not framework references should live in separate repositories (see [`templates/app`](../templates/app/) and [apps_creating.md](apps_creating.md)).

## Names

**One id:** folder = `app.json` `"name"` = CMake target (the build keeps `-` in the target).

| Kind | Id | Where |
|------|----|-------|
| Host example | `example-<Name>` | `examples/example-<Name>/` in this repo |
| Pack example | `example-<Name>` | `packs/<pack>/examples/example-<Name>/` |
| Product app | brand id (no prefix) | Its own repo, started from [`templates/app`](../templates/app/) |

Every in-tree example (host or pack) uses the `example-` prefix so the exe is never a bare short name (`example-pixel`, not `pixel`). Product hosts use a brand id (`pixelplotter`, `Relay`, `Illustrator`).

Examples already in this tree keep the id they have: `minimal`, `oscHost`, `glEditor`, `calendar`, `svgEditor`, `ufomat`. New folders use the prefix.

## Structure

- Each example lives in its own subdirectory under `examples/` (e.g., `examples/oscHost/`).
- Each example contains `app.h`, `app.cpp`, `main.cpp`, `app.json`, and a `CMakeLists.txt` that nests RigKit and calls `add_rigkit_application`.
- Configure per example: `cmake -S examples/<name> -B examples/<name>/build`.
- Binaries land under `examples/<name>/build/bin/` with runtime `data/` next to the exe.

## In-tree examples

| Example | Role |
|---------|------|
| `minimal` | Creator + mesh + hierarchy proof |
| `oscHost` | Contract / host reference (`--author` / `--show`; OSC via `rigOsc`, `--smoke-osc`; Look `CUiPanel` on `look`) |
| `glEditor` | GLSL shader preview shell |
| `calendar` | Content scheduler - `CContentItem` month view persisted with **rigSQLite** (needs local `packs/rigSQLite/` until the pack remote exists; not in host CI yet) |
| `ufomat` | UFOMAT - UFO source editor (`rigFontComponent` + `rigFont` + `rigUfo`; `--smoke` / `--smoke-ttf`) |
| `svgEditor` | Artboard Kit - toolbar, layers, SVG / DXF import (`--smoke`) |
| `example-svgAnimator` | SVG path playback - `rigSvg` into `CPath`, `CTween` / `STweens` slides one path (`--smoke`) |
| `example-pixelEditor` | Pixel layers, paint, Rig brush packs, PSD IO (`--smoke`) |
| `example-studio` | Vector + Pixel packs; App > Workspace switches chrome (`--smoke`) |
| `example-stage` | Stage - 3D scene, materials, Jolt spheres/cloth, glTF prop, Python `stage` API. Editor target plus `example-stage-play` (`--smoke`, `--present`, doctest) |
| `example-joints` | Open a `.rig` with `rig.sim.joint` entities and drag the axes (kinematic sliders/hinges, Jolt rigid pairs, `--rig=<file>`, `--smoke`) |
| `example-party` | Third-person party floor: 3D cursor, presents, pull-string poppers, Windows > Models (`--smoke`) |
| `example-balloonParticles` | Grid floor, orbit camera, yellow crosshair pointer, hold-to-spawn 3D balloons with rope physics and a soft pop per balloon (`--smoke`) |

Product apps (out of tree) live next to RigKit, not under `examples/`. Brand checkouts such as `../pixelplotter` or `../Relay` ([Relay](https://github.com/GitBruno/relayout)) are product hosts; `example-svgAnimator` is the in-repo playback reference for that example.

## Adding a new example

1. Copy an example: `cp -r examples/minimal examples/example-myNewDemo`
2. Edit `app.json` so `"name"` is `example-myNewDemo` (folder = name = CMake target), plus SPDX `license` and pack `dependencies`. Implement `IApp` in `app.h` / `app.cpp`.
3. Configure and build from that folder:

```bash
cmake -S examples/example-myNewDemo -B examples/example-myNewDemo/build
cmake --build examples/example-myNewDemo/build --target example-myNewDemo
```

For a product app outside this repo, see [apps_creating.md](apps_creating.md).

## Framework Integration

- Examples use the shared framework in `src/`:
  - Entity-Component-System (ECS)
  - Rendering backends (OpenGL, Blend2D via packs, etc.)
  - UI via optional packs such as `rigImGui`
- Pack deps are declared per-example in `app.json` and resolved by `cmake/RigKitPacks.cmake`.
- `app.json` must include SPDX `"license"` (same gate as `pack.json` - CI / `check-invariants`).

## Minimal skeleton

Default size, title, and MSAA sample count live in `app.json` `window` (the OS title is the app name, not the open document). The constructor does not set them. A saved `host.app` size overrides that default after the first launch.

```cpp
#include "core/U_core.h"

class MyApp : public rigkit::IApp {
public:
    void setup()  override {
        // Sketches (clean canvas until Ctrl+E): m_engine->enableEditMode(true);
    }
    void update(float dt) override {}
    void draw()   override {}
};

int main(int argc, char *argv[]) {
    auto app = std::make_unique<MyApp>();
    rigkit::RigKitEngine engine(std::move(app), {}, argc, argv);
    engine.run();
}
```

See `examples/oscHost/` for the host reference (author + show modes).

## How to build an example

1. Configure from the example folder:
   ```sh
   cmake -S examples/oscHost -B examples/oscHost/build
   ```
2. Build (target name from `app.json` `name`, or the folder name):
   ```sh
   cmake --build examples/oscHost/build --target example-oscHost
   ```
3. Run from `examples/oscHost/build/bin/`.

## Framework usage notes

- Each example implements `IApp` and is started from `main.cpp` via `RigKitEngine`.
- Prefer umbrella headers where available, from app `.cpp` (`#include "core/U_core.h"`, `#include "U_rigComponent.h"`). Pack sources keep leaf includes. See [includes.md](includes.md).
