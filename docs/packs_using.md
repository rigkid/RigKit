# Using ECS packs from apps and packs

This page covers the **seams** between the host, data packs, code packs, and UI chrome. For the full inventory of known and planned packs see [packs_catalog.md](packs_catalog.md); public supported remotes live in [`docs/api/pack-remotes.txt`](api/pack-remotes.txt). Naming and branch rules: [packs/README.md](../packs/README.md#naming). Host seam rules: [contract/seams.md](contract/seams.md).

## Pack seams

Packs stay decoupled across three boundaries: **layer split** (data, code, chrome), **host seams** (`src/`), and **pack-to-pack seams** (registries and trunk interfaces).

### 1. Layer split (data, code, UI)

| Layer | Examples | Owns | Never owns |
|-------|----------|------|------------|
| **Data pack** (`*Component`, `rigColorspace`, `rigComposition`) | `rigComponent`, `rigPlotComponent`, `rigNodeComponent`, `rigPixelComponent` | Plain POD `C*` structs, `GetProperties()`, `registerComponent<T>`, pure helpers over that POD | Update/Draw systems, Dear ImGui / panels, GPU or window handles |
| **Code pack** (engine, I/O, present, `*Edit`) | `rigSystems`, `rig3D`, `rigRender3D`, `rigProject`, `rigPlotter`, `rigAudio`, `rigSvg`, `rigMeshEdit` | SUDE systems, `.rig` codecs, file/network/device I/O, GLES/Blend2D present, domain pipelines | Portable POD definitions belonging to a data pack, unguarded Dear ImGui (`#if defined(RIGKIT_HAS_RIGIMGUI)` only) |
| **UI chrome pack** (`rigGui`, `rigImGui`, `rigImTui`, `*Ui`) | `rigGui`, `rigImGui`, `rigImTui`, `rigPlotterUi`, `rigVectorUi`, `rigLlmUi` | Toolkit-free shell state (`rigGui`), `IMui` fulfillment, dock panels, toolbars, viewport overlays | Scene rendering (GL shaders/FBOs, tessellation), portable POD definitions |

### 2. Host seams (`src/`)

Core (`MEcs`, `MPack`, `MRendering`) provides thin registration and dispatch — no domain headers in `src/`.

| Seam | Home | How packs attach |
|------|------|------------------|
| `IPack` | `src/core/pack/` | Lifecycle (`init` / `setup` / `update` / `draw` / `cleanup`, `onUiAttached`); identity and dependency sort come from `pack.json` |
| `MEcs` registers | `src/ecs/` | `registerComponent<T>` (catalog read by Properties) and `registerSystem(name, phase, fn)` (Update / Draw) |
| `IRenderer` + `ITextBackend` | `src/rendering/` | Swappable 2D present (`OpenGLRenderer` default, `rigBlend2D` optional) and filled text (`rigVarFont`) |
| `IMui` | `src/core/` | Optional author chrome (`rigImGui`, `rigImTui`); detached in show / headless mode |

### 3. Cross-pack seams (registries and trunks)

Packs talk across pack boundaries through **registries** (function/codec tables) or **trunk interfaces** — never by pulling heavy leaves into core or into sibling trunks.

**Shared host-level pack seams**

| Seam | Home | Filled by | Used by |
|------|------|-----------|---------|
| `ComponentSerializerRegistry` (`project::addSerializer<T>` on `MEcs::serializers()`) | Host `src/ecs/` (`MEcs`) | Code packs that fulfill each POD (`rigSystems`, `rig3D`, `rigPlotter`, `rigLayout`, ...) | `.rig` document load / save (`rigProject` walks the registry; never includes domain headers) |
| `GuiShell` (`CommandRegistry`, `SurfaceRegistry`, `ActiveContext`, `PanelIds`) | **rigGui** | Apps and `*Ui` packs (toolkit-free; zero Dear ImGui / GL) | `rigImGui`, `rigImTui`, and web chrome — survives chrome swaps |

**Capability registries (per-`MEcs` on `ecs.registry().ctx()`)**

On-demand tables stored in the ECS context — not Update/Draw systems and not `.rig` codecs:

| Registry | Home | Filled by | Used by |
|----------|------|-----------|---------|
| `PlotFormatRegistry` | **rigPlotComponent** | `rigSvg` / `rigDxf` / `rigGCode` `setup()` (`registerPlotFormats` / `registerPlotImport`) | `VectorDoc::importFile` / `exportFile` |
| `PlotPipelineRegistry` | **rigPlotComponent** | `rigPlotFinders` / `rigPotrace` / `rigPainty` / `rigPlotProcessors` / `rigPlotGenerators` `setup()` | `VectorDoc` generate / prepare paths |
| `PlotEmitRegistry` | **rigPlotComponent** | `rigGCode` `setup()` (`registerPlotEmit`) | `VectorDoc::exportGCode` / `PlotInjections` snippet preview |
| `StampRegistry` | **rigPlotComponent** | `rigPlotStamp` `setup()` | `VectorDoc` / `rigPlotterUi` stamp grids and calibration sheets |
| `PixelFormatRegistry` | **rigPixelComponent** | `rigPixel` `setup()` (still + optional `rigPsd` / `rigPdfWrite`) | `PixelDoc::importFile` / `exportFile` |
| `PixelEffectRegistry` | **rigPixelComponent** | `rigPixelFx` `setup()` (or custom effect packs) | `SPixelUpdate` / `rigPixel` chain drive slots & catalog |
| `PixelStepUiRegistry` | **rigPixelUi** | `rigPixelUi` `setup()` (built-in drawers when `rigPixelFx` is linked) + custom packs | `drawStepSettings` |

Apps opt into format, pipeline, and emit packs via `registerPack` (and `app.json` deps). **rigPlotter** stays thin: **rigPlotComponent** + **rigProject** (no hard **rigGCode** or GPL finders). UI gates Import/Export with `canImportFormat` / `canExportFormat` and G-code Output with `canEmitGCode`. Plot and Pixel stay parallel domain sessions — not one shared doc interface.

**Trunk interfaces (fulfillment to fulfillment)**

Virtual seams between a domain trunk and swappable leaves live on the trunk pack, not in `src/`:

| Interface | Trunk pack | Leaves / fulfillments |
|-----------|------------|-----------------------|
| `ISynth`, `ISendFx` | **rigAudio** | `rigOpen303`, `rigDexed`, `rigScope`, app synths / FX |
| `ISimBackend` | **rigPhysics** | `rigJolt` |
| `ILlmBackend` | **rigLlm** | `rigLlama`, `rigColibri` |
| `IGenImageBackend` | **rigGenImage** | Built-in Hugging Face backend, `rigStableDiffusion` |
| `IPixelFeeder` | **rigPixel** | Host-wired vector / region feeder (keeps MIT pixel engine free of GPL finders) |

**Medium trunks (concrete types, no virtuals)**

Shared transport/catalog trunks expose plain C++ types that leaves link directly: **rigSerial** (`rigGrbl`, `rigEnttec`), **rigNet** (`rigGrbl`, `rigMoonraker`, `rigSacn`), **rigDmx** (`rigSacn`, `rigEnttec`), and **rigAssetLib** (`rigAssetUi`). Packs that also target ESP32/MCU (**rigEspnow**, **rigNet**, **rigDmx**, **rigSacn**) keep a host-free C++17 core, guard `rigkit` behind `if(TARGET rigkit)`, and ship `library.json` ([packs/README.md](../packs/README.md#dual-target-packs), enforced by `tools/check-invariants.sh` Gate I).

In-org **basics** (`rigComponent`, `rigSystems`, `rigProject`, `rigImGui`) are git submodules on the host. Optional packs are cloned locally or fetched via CPM at a pinned **`ref`**. Survey [packs_catalog.md](packs_catalog.md) before scaffolding; then [`templates/rigTemplate`](../templates/rigTemplate/) - see [packs/README.md](../packs/README.md#new-pack).

## Component authority (where types live)

Pick a home before writing systems or UI. Agents: [rigkit-data](../skills/rigkit-data/SKILL.md).

| Home | Owns | Examples |
|------|------|----------|
| Host `src/ecs/components/` | Host-bound leftovers only - do not grow for new portable meaning | `CEvent` (menu/UI action data; `std::any` payload keeps it host-only) |
| **rigComponent** | Generic reusable PODs - grow here; keep thin | `CTransform`, `CCanvas`, `CCamera`, `CLight`, `CPalette`, `CIndexedAtlas`, `CFaceSelection`, `CEdgeSelection`, `CShape`, `CMesh`, `CSpline3d`, `CNurbsSurface`, `CDrawStyle`, `CSelection`, `CScreenCast`, `CScreenCastReceive`, `CCastReceiver` |
| Domain data pack | Product-specific PODs (+ codecs / pure helpers over that POD) | `rigProjectComponent` (`CProject`, `CPage`); `rigShowComponent` (`CVisualizer`, analysis); `rigCadComponent` (`CCad*`); `rigMusicComponent` (`CMusicClock` / `CMusicTransport`); `rigAnimComponent` (`CTween` / `CModLfo` / `CModBinding`); `rigPlotComponent` (`CPaths`, ...); `rigNodeComponent` (`CNodeGraph`) |
| Code pack | Systems / I/O / UI - not portable component homes | `rigSystems`, `rigRender3D`, `rigObj`, `rigAssimp` (leaf), `rigOpenCV` (leaf), `rigPdfWrite` (leaf), `rigEthereum` (leaf), `rigScreenCast` (leaf), `rigMeshEdit`, `rigNodeEditor`, `rigPlotter`, `rigPlotFinders`, `rigTrace`, `rigSvg`, `rigImGui` |
| App | Prototypes until promotion to `rigComponent` or a domain data pack | one-off app structs |

A data pack is **components-first**, not “literally only `struct` files.” Allowed: `C*` PODs, `GetProperties`, `registerComponent`, pure helpers over the POD (graph construction, catalog shapes, flatten). Forbidden: Update/Draw systems, ImGui panels, GPU/window handles in components. Engines (e.g. PlotDoc) and editors stay in **code** packs.

**Codec policy (hybrid).** A `.rig` codec is filed by the code pack that fulfills the PODs (2D/spatial/sketch floor by `rigSystems`, 3D scene by `rig3D`, CAD by `rigManifold`, mesh-edit by `rigMeshEdit`, node by `rigNode`, pixel by `rigPixel`, plotter by `rigPlotter`, layout/story/book by `rigLayout`, font by `rigFont`, pages by `rigProject`) - not by the data pack that registers the component. Named exceptions keep their codecs at home: **rigShowComponent** (no code pack), **rigColorspace** (its own domain home). Moving a codec requires a consumer list first: every app that loads the data pack without the code pack must be shown not to need document IO. Apps that register **rigRender3D** / **rigMeshEdit** / **rigManifold** must also `registerPack` **rig3D** (CMake may nest-fetch it; runtime registration is still required).

**Decisions on record:**
- Transport PODs (`COscEndpoint`, `CNetworkIdentity`, `CSerial`, `CNetScan`, `CNetHost`, `COnChainArt`) stay in their code packs: session/transport state, no `.rig` codec, no second consumer. No shared IO data pack until one exists.
- Cast PODs (`CScreenCast`, `CScreenCastReceive`, `CCastReceiver`) stay on the floor in `rigComponent`: generic scene data with two independent consumers (`rigScreenCast`, `rigPixel`).
- Layout bake markers (`CLayoutBake`, `CLayoutOverflowPage`, `CLayoutMasterItem`) are transient engine state in `rigLayout` - component types, never catalog names. `CLayoutTextVariable` stays registered (artist-editable folio tokens).
- **rigColorspace** and **rigComposition** keep their shipped ids (no `Component` suffix). They are domain data homes; a rename breaks every consumer manifest for symmetry alone.

Serialize from the **code** pack that fulfills the POD: `project::addSerializer<T>(...)` in that pack's `setup()`. Data packs announce the type (`ecs->registerComponent`). **rigProject** walks `MEcs::serializers()` and writes the document. Envelope PODs (`CPage`) live in **rigProjectComponent**. Floor sketch codecs live in **rigSystems**; 3D scene codecs live in **rig3D**. Do not grow a kitchen-sink serializer list inside **rigProject**.

```cpp
#include "ecs/AddSerializer.h"

// In the owning pack's setup():
if (auto* ecs = getEngine()->getECSManager()) {
	rigkit::project::addSerializer<MyComponent>(
		ecs->serializers(), "MyComponent", "x.rigkit.my_component",
		serializeMyComponent, deserializeMyComponent);
	// Trivial cases:
	// addBoolMemberSerializer<CSelectable, &CSelectable::enabled>(..., "enabled");
	// addMarkerSerializer<CGroup>(..., "rig.spatial.group");
}
```

## Define a data component

```cpp
// In your app or a data pack - plain struct only
struct MyComponent {
	float brightness = 1.0f;
	std::vector<sProp> GetProperties() {
		return {{0, "Brightness", EPT_FLOAT, &brightness}};
	}
};
```

## Register it (from setup code, not inside the struct)

```cpp
ecs->registerComponent<MyComponent>("MyComponent", true);
```

rigImGui Properties iterates the catalog - no hardcoded type list.

## Register a system (rigSystems lane)

```cpp
// A system is a plain function over the data - pass it straight in.
void MySim(MEcs& ecs, float dt);   // mutate component data
void MyPresent(MEcs& ecs);         // ecs.getPresentRenderer() then present

ecs->registerSystem("MySim", SystemPhase::Update, MySim);
ecs->registerSystem("MyPresent", SystemPhase::Draw, MyPresent);
```

The manager binds itself, so a system takes only what it uses - `void(MEcs&, float)`, `void(MEcs&)`, `void(float)` or `void()`. Never write a lambda whose only job is to forward `MEcs&` back to the manager you registered on.

The name is the entry's identity: same name + phase replaces, so a pack that runs `setup()` again (`MPack::reloadPack`) does not end up running its systems twice.

## Bootstrap order

`initAll` orders init, setup, update, and draw from each pack's `pack.json` `dependencies`. `registerPack` copies that list onto the pack, then replaces call order with the sort.

Register every pack the app uses. The sort does not create a dependency that was never registered. A pack with an empty `dependencies` list, including **rigImGui**, has no edge to the others. Put the edge in `pack.json` when one pack's `setup` must run after another.

**Register then get.** `MPack` owns the `shared_ptr`. Apps that need a typed handle after bootstrap look it up by pack class:

```cpp
packs->registerPack<rigkit::rigProject>();
packs->registerPack<rigkit::rigPlotter>();
packs->registerPack<rigkit::rigImGui>();
packs->registerPack<rigkit::rigVectorUi>(); // or rigPlotterUi
packs->initAll();
packs->setupAll();

m_document = packs->getPack<rigkit::rigProject>();
m_plotter  = packs->getPack<rigkit::rigPlotter>();
```

Fire-and-forget packs stay as `registerPack<T>()` with no member. Plotter/SVG UI packs resolve `rigPlotter` / `rigProject` in their own `setup()` when setters are omitted.

`registerPack<T>(args...)` constructs and owns the instance; the `shared_ptr` overload remains for data-driven registration (PackLoader / manifests). `getPack<T>()` keys on the pack class, so the id lives in one place and a wrong type is a compile error. The name overload `getPack("rigProject")` returns `IPack` and stays for enable/disable, settings, and dependency lookups.

> SUDE bootstrap: `examples/oscHost`. Creators + meshes: `examples/minimal`. CAD CSG: `packs/rigManifold/examples/cad`.
