# Using ECS packs from apps and packs

**One id** (spoken name = folder = manifests) plus suffixes (`*Component`, `*Editor`, `*Ui`) and what a **data pack** may contain: [packs/README.md](../packs/README.md#naming).

## Pack split (data vs code)

| Pack | Role |
|------|------|
| **rigComponent** | Data-only POD components + `GetProperties` - **no systems** |
| **rigSystems** | Update/Draw systems that register on `MEcs` |
| **rigRender3D** | GLES mesh present when an active `CCamera` exists |
| **rigObj** | Wavefront OBJ load/save for `CMesh` (tinyobjloader) |
| **rigPdfWrite** | PDF emit from `CPage` / paths / shaped `CText` (PDF-Writer + ImVarFont core; leaf) |
| **rigStoryComponent** | Story PODs (`CStoryFlow`, paragraph, table, named styles) - DATA ONLY |
| **rigLayoutComponent** | Layout PODs (master, facing, visual styles, frame chain, book binding) - DATA ONLY |
| **rigLayout** | Compose engine - story to placed `CText` on pages (Setup bake) |
| **rigEthereum** | On-chain art record POD + keccak256 / wallet submit intent (leaf; existing wallet; no keys) |
| **rigAssimp** | Optional Assimp multi-format to `CMesh` (leaf; app opt-in only) |
| **rigOpenCV** | Optional OpenCV Raster bridge (leaf; FetchContent core+imgproc; app opt-in only) |
| **rigMeshEdit** | ImGuizmo TRS edit for selected `CTransform` |
| **rigNodeComponent** | Generic node-graph PODs (`CNodeGraph`) + pure graph helpers - DATA ONLY. Artist guide: [nodes.md](nodes.md) |
| **rigNode** | Node graph code - evaluation, `SGraphEval`, catalog, buses, `.rig` codecs over `CNodeGraph` |
| **rigNodeEditor** | ImGui editor over `CNodeGraph` ([nodes.md](nodes.md)) |
| **rigProjectComponent** | Project envelope PODs (`CProject`, `CPage`, `FaceInsets`) - DATA ONLY |
| **rigProject** | `.rig` document IO + host session (document = portable `.rig`, or `.rigz` when files travel with it; this pack writes the JSON; project = host session) |
| **rigImGui** | Properties/Debug read the **component catalog** |
| **rigNet** | TCP / WebSocket stream helpers (`TcpStream`, `WsClient`). Trunk for **rigGrbl** network media |
| **rigNetScan** | LAN TCP connect scan over `CNetScan` / `CNetHost`; `IpScannerWindow` on rigImGui |
| **rigSerial** | Serial medium (`CSerial` / `rig.io.serial`) + port + optional monitor. Trunk for **rigGrbl** / **rigEnttec** |
| **rigDmx** | DMX512 universe buffer. Trunk for **rigSacn** / **rigEnttec** |
| **rigSacn** | sACN / E1.31 over **rigDmx** (leaf) |
| **rigEnttec** | Enttec USB PRO over **rigDmx** + **rigSerial** (leaf) |
| **rigGrbl** | GRBL lines over **rigSerial** / Telnet / WebSocket (leaf) |

Core (`MEcs`) only provides thin `registerComponent` / `registerSystem` glue.

### Capability registries (format and pipeline)

On-demand per-`MEcs` tables on `ecs.registry().ctx()` - not ECS Update/Draw systems and not `.rig` codecs:

| Registry | Home | Filled by | Used by |
|----------|------|-----------|---------|
| `PlotFormatRegistry` | **rigPlotComponent** | `rigSvg` / `rigDxf` / `rigGCode` `setup()` (`registerPlotFormats` / `registerPlotImport`) | `VectorDoc::importFile` / `exportFile` |
| `PlotPipelineRegistry` | **rigPlotComponent** | `rigPlotFinders` / `rigPlotProcessors` / `rigPlotGenerators` `setup()` (`registerPlotPipeline`) | `VectorDoc` generate / prepare / stamp paths |
| `PlotEmitRegistry` | **rigPlotComponent** | `rigGCode` `setup()` (`registerPlotEmit`) | `VectorDoc::exportGCode` / `PlotInjections` snippet preview |
| `PixelFormatRegistry` | **rigPixelPlotComponent** | `rigPixelPlotter` `setup()` (still + PDF when linked); `rigPsd` `setup()` (`registerPixelFormats`) | `PixelDoc::importFile` / `exportFile` |

Apps opt into format, pipeline, and emit packs via `registerPack` (or `app.json` deps). **rigPlotter** stays thin: **rigPlotComponent** + **rigProject** (no hard **rigGCode**). SVG / DXF / finders / processors / generators / G-code emit register when those packs load. UI gates Import/Export with `canImportFormat` / `canExportFormat` and G-code Output with `canEmitGCode`. Plot and Pixel stay parallel domain sessions - not one shared doc interface.

In-org **basics** (`rigComponent`, `rigSystems`, `rigProject`, `rigImGui`) are git submodules on the host. Optional packs (e.g. `rigOsc`, `rigBlend2D`, plotter family) are cloned locally or fetched via CPM at a pinned **`ref`**. Survey [packs_catalog.md](packs_catalog.md) before scaffolding; then [`templates/rigTemplate`](../templates/rigTemplate/) - see [packs/README.md](../packs/README.md#new-pack).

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

**Codec policy (hybrid).** A `.rig` codec is filed by the code pack that fulfills the PODs (floor PODs by `rigSystems`, CAD by `rigManifold`, node by `rigNode`, pixel by `rigPixelPlotter`, layout/story/book by `rigLayout`, font by `rigFont`, pages by `rigProject`) - not by the data pack that registers the component. Named exceptions keep their codecs at home: **rigPlotComponent** (many peer consumers), **rigShowComponent** (no code pack), **rigColorspace** (its own domain home). Moving a codec requires a consumer list first: every app that loads the data pack without the code pack must be shown not to need document IO.

**Decisions on record:**
- Transport PODs (`COscEndpoint`, `CNetworkIdentity`, `CSerial`, `CNetScan`, `CNetHost`, `COnChainArt`) stay in their code packs: session/transport state, no `.rig` codec, no second consumer. No shared IO data pack until one exists.
- Cast PODs (`CScreenCast`, `CScreenCastReceive`, `CCastReceiver`) stay on the floor in `rigComponent`: generic scene data with two independent consumers (`rigScreenCast`, `rigPixelPlotter`).
- Layout bake markers (`CLayoutBake`, `CLayoutOverflowPage`, `CLayoutMasterItem`) are transient engine state in `rigLayout` - component types, never catalog names. `CLayoutTextVariable` stays registered (artist-editable folio tokens).
- **rigColorspace** and **rigComposition** keep their shipped ids (no `Component` suffix). They are domain data homes; a rename breaks every consumer manifest for symmetry alone.

Serialize from the **code** pack that fulfills the POD: `project::addSerializer<T>(...)` in that pack's `setup()`. Data packs announce the type (`ecs->registerComponent`). **rigProject** walks the registry and writes the document. Envelope PODs (`CPage`) live in **rigProjectComponent**. Floor sketch codecs live in **rigSystems**. Do not grow a kitchen-sink serializer list inside **rigProject**.

```cpp
#include "AddSerializer.h"
#include "rigProject.h"

// In the owning pack's setup(), after getPack succeeds:
if (auto* doc = getPack<rigkit::rigProject>("rigProject")) {
	rigkit::project::addSerializer<MyComponent>(
		doc->serializer().registry(), "MyComponent", "x.rigkit.my_component",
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

> SUDE bootstrap: `examples/oscHost`. Creators + meshes: `examples/minimal`. CAD CSG: `packs/rigManifold/examples/cad`. Sprite sheet: `packs/rigComponent/examples/pixel` (rename to `example-*` when touched).
