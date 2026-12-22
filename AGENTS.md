# Agents

**AI collaboration is invited.** Same commandments and gates as humans - load this file, obey them, verify before you claim done.

## The Ten Commandments

Hard rules. Details below. Full text: [docs/contract/commandments.md](docs/contract/commandments.md).

1. **Data before code.** Name the POD fields first. No panel, system, or helper until the entity meaning is plain data.
2. **Pi is the floor.** If it does not compile and run smooth on Raspberry Pi, it is not the product.
3. **Rebuilds stay cheap.** Thin core, pack weight, narrow includes. A coffee-break compile is a design bug.
4. **rigComponent = data. rigSystems = code.** Never blur that for convenience. Behavior packs read data; they do not become the data.
5. **Creators teach; managers serve packs.** Artists get `makeRect` / `setup`-`update`-`draw`. `M*` stays for internals.
6. **One vocabulary.** Pack ≠ addon. **RigWorks** (**Rig** in running text) = zero-code framework (grammar + entity/component POD + schemas). **RigKit** = coded Rig host (this repo) - **floor is SUDE + ECS**. Contract/framework ≠ fulfillment. Host ≠ distribution. Same words everywhere - kill synonyms. Product hosts: **Viewer presents** ([RigViewer](https://github.com/rigkid/RigViewer)); **Player plays** ([RigPlayer](https://github.com/rigkid/RigPlayer)). "Cart" is PicoForge vocabulary - here it is just a **document** (`.rig`). Do not blur look vs play.
7. **Stand on shoulders.** Prefer an existing library over writing our own - only when it shares our spirit (Pi-cheap, data-friendly, rebuild-cheap, artist-warm), does what we need, and we can change it. Do not reinvent the wheel. Do not invent Mars (a wrong-spirit megastack or a parallel planet just to own every line).
8. **Seams stay small.** Extend through packs, `IApp`, `IMui`, POD + register. No second scene graph. No ceremony trees.
9. **No UI toolkit in `src/`.** UI through `IMui`; **rigImGui** is a fulfillment, not Rig.
10. **Gates over gospel.** Format, contract smoke, and the example you touched must pass before you call it done. Load-bearing rules get CI - not essays. Refuse the fog: explicit non-goals, next-year docs only, no archaeology, no hallucinated scope. **No fake stubs:** never ship a product path that pretends to work (no-op UI, empty remote, “not implemented yet”). Reserving POD / enum surface for a known port is fine - fulfillments and Kit UI expose only what runs.

Machine checks: `./tools/check-invariants.sh` (on Windows, run from Git Bash). Call out **Pi risk** and **rebuild-cost risk** in the PR when the change is heavy.

## First layer: NO CODE JUST DATA

Before writing systems, UI, or helpers: **what plain fields does the entity need?**

Portable meaning = POD / plain component data (+ schemas that can travel). Code is fulfillment.

- Components hold numbers, small structs, strings, entity ids - not window pointers, GPU handles, UI toolkit types, or `std::function` behavior.
- Optional `GetProperties()` is editor metadata over those fields (`src/ecs/PropertyReflection.h`).
- Systems, rigImGui panels, and GPU resources live in host / packs - they read and mutate data; they are not the data layer.
- Prefer config / properties over hardcoded behavior.
- Do not widen the gap: some host components already violate purity; new work should move toward a complete data layer, not away from it.

When a request jumps to a new panel or system, stop and name the fields first. Load `skills/rigkit-data` for authoring details.

## Raspberry Pi is the floor

**If it does not compile and run smoothly on Raspberry Pi, it is not the product.** Desktop convenience never wins over Pi.

**Floor board:** Raspberry Pi **5** (arm64) + **AI HAT+ 2** (Hailo-10H). Legacy vision-only: original **AI HAT+** (Hailo-8L / Hailo-8). Details, dual-lane AI, and verify rows: [docs/contract/pi-host.md](docs/contract/pi-host.md), [docs/contract/ai-lanes.md](docs/contract/ai-lanes.md).

Before considering work done (and before any commit you are asked to make), gate every change:

1. **Compile on Pi** - C++20 / CMake path that builds on Raspberry Pi OS (arm64 on Pi 5). No Windows-only or x86-only assumptions in first-party code. Prefer GLES-friendly paths (RigKit already selects GLES2 on `__arm__` / `__aarch64__`).
2. **Run smooth on Pi** - long-running Setup/Update/Draw suitable for media installs (including with AI HAT+ fitted). Avoid needless per-frame allocs, heavy sync work on the hot path, desktop-GPU-only features, and UI that assumes a powerful machine. Prefer data + thin systems over clever frameworks.

Reference verify: [docs/contract/pi-host.md](docs/contract/pi-host.md) - build + `examples/oscHost --show` / `--author` on the floor board. Until hardware is available, still design and review as if Pi 5 + AI HAT+ 2 is the target; desktop smoke of `example-oscHost` is the interim check, not a free pass for desktop-only cost. Do not assume Hailo accelerates every pack (Colibri GGUF does not; Pi LLM is a planned **rigHailoGenAI** leaf over `hailo-ollama`).

Agents must raise Pi risk explicitly when a change looks heavy, platform-specific, or untested for arm64/GLES.

## Fast rebuilds (why this exists)

A main reason RigKit exists is that **prototype rebuilds must stay quick** - edit, build the example you care about, run. Not a coffee-break compile.

Aim for strict modules and incremental rebuilds (seconds, not coffee), with Pi as a real target. Full DLL/shader hot-reload is later; structure must not block it.

Treat rebuild time as an architecture constraint, same class as Pi and data-layer:

- **Thin core** - keep `rigkit` small; put weight in **packs** (`rigComponent`, `rigSystems`, `rigImGui`, ...) so changing UI/systems does not rebuild the world. Debug stays modular (separate static libs); Release apps stay statically linked.
- **Narrow includes** - prefer forward declarations; avoid umbrella headers in core `.cpp` / hot headers; no UI toolkit / GPU / heavy templates in widely included core headers. New weight goes in an **pack `.cpp`**, not a hot core header.
- **Localize change** - prefer editing one `.cpp` / one pack over widening a hot header that forces a full cascade. Call out when a change widens hot headers.
- **No monolithic deps in core** - do not reintroduce “link everything” habits that make every tweak expensive.
- **Target the example** - build from the example folder: `cmake -S examples/oscHost -B examples/oscHost/build`. Each example owns its tree; do not fold all apps into a root mega-build.
- **Tidy build trees** - examples: `examples/<name>/build/` only. Root `build/` is optional (docs / ESP32 tool). Never create parallel `build-*` scratch dirs; reconfigure in place or delete. Scratch trees are gitignored but still litter the working copy.
- **Runtime data next to the exe** - `<exeDir>/data/...`, never cwd-relative for shipped assets. `rigkit::appPaths` + CMake `POST_BUILD` deploy.
- **Self-contained Windows `build/bin/`** - copying an app's `build/bin/` to another Windows PC must run without MSYS2 on `PATH`. `add_rigkit_application` links the MinGW GCC/C++/winpthread runtime statically (`-static-libgcc`, `-static-libstdc++`, static `winpthread`) and deploys any remaining non-system runtime DLLs via `cmake/RigKitDeployWinDeps.cmake` at `POST_BUILD` (`tools/check-invariants.sh`). Do not ship apps that depend on host-only toolchain DLLs (`libwinpthread-1.dll`, `libstdc++-6.dll`, `libgcc_s_seh-1.dll`).
- **GLES parity:** optional desktop [ANGLE](https://github.com/google/angle) via `-DRIGKIT_USE_ANGLE=ON` (+ `RIGKIT_ANGLE_ROOT` or vcpkg). Compiles the same GLES path as Pi. **Never** on ARM/Pi (CMake errors). Default desktop = OpenGL.

If a design would make everyday prototypes rebuild the universe, reject or split it. Call out rebuild-cost risk explicitly.

## Author friendliness

RigKit is friendly to write: short `setup` / `update` / `draw`, helpers that do one obvious thing, sensible defaults, and a path where you create a shape and see it without learning managers first. Agents and core authors must design for **that** person - not only for framework internals.

| Surface | Direction |
|---------|-----------|
| App (SUDE) | `IApp` - keep the happy path here |
| Draw a circle / set a color | Thin **artist helpers** (free functions or small façade) over `Graphics` / Canvas - not “get the manager, call three methods” |
| Make a shape / entity / mesh | **Creators** that write **POD components** (`CTransform` + `CShape` / `CMesh` + ...); host Draw + `rigSystems` present them |
| Optional weight | Packs; rigImGui optional for show mode |

**“Factories” here means convenience creators, not GoF Abstract Factory trees.** Prefer:

```cpp
// Good: friendly, data underneath
auto e = rig::makeRect(ecs, x, y, w, h, fill);
auto m = rig::makeMeshTriangle(ecs, a, b, c, fill); // meshes are first-class data

// Bad: ceremony that teaches managers first
engine->getECSManager()->addComponent<CShape>(...);
```

Rules for API changes:

1. Can an artist use this from `draw()` / `setup()` without knowing `MEcs` / `MRendering`?
2. Does the helper only **set data** (or call an existing present path) - not invent a second scene graph?
3. Naming stays clear and boring (`makeRect`, `makeMesh`, `setFill`, `circle`) - warmth over enterprise jargon.
4. Internals (`I*`, `M*`, registers) stay available for packs; they are not the default teaching surface.
5. Meshes stay POD (`CMesh` positions/indices/mode) - love them, don't wrap them in behavior objects.

See [docs/authoring.md](docs/authoring.md).

## What this repo is

**RigKit** **is Rig**: a coded host of **[RigWorks](https://github.com/rigkid/RigWorks)** - SUDE loop, ECS composition, optional **rigImGui** (**Rig + UI**) in the default distribution. Rig is the shared vocabulary + POD schemas; this repo stays named RigKit. Product apps live in their own repos; in-tree samples live under `examples/`. Raspberry Pi is the minimum full host. Builds stay fast enough to prototype against. The **user coding experience** stays friendly on top of the data layer.

## Pack layout (data vs code)

| Piece | Home |
|-------|------|
| Host runtime | `src/` (not a pack) |
| Generic POD components | **rigComponent** - DATA ONLY |
| Show deck + analysis PODs | **rigShowComponent** - DATA ONLY (`CVisualizer`, `CAudioAnalysis`, `CPictureAnalysis`) |
| Vision request PODs + `rig.vision.*` codecs | **rigVisionComponent** - DATA ONLY (`CVisionDevice`, `CVisionModel`, `CVisionDetect`, `CVisionSegment`, `CVisionPose`, `CVisionDepth`) |
| Hailo NPU vision (Pi 5 + AI HAT+ 2 / HAT+) | **rigHailo** - CODE / IO, **leaf** on **rigVisionComponent** (HailoRT HEF pose/detect, optional `rigNodeBus` `PoseBus`) |
| ONNX Runtime vision (desktop / Pi CPU) | **rigOnnx** - CODE / IO, **leaf** on **rigVisionComponent** + **rigImage** (prebuilt ONNX Runtime; `.onnx` from shared `vision/` store) |
| Sugiyama DAG graph layout | **rigGraphLayout** - CODE, **leaf** (variable-sized boxes + routed edge polylines, MIT) |
| CAD solid / datum PODs | **rigCadComponent** - DATA ONLY (`CCad*`, `rig.cad.*`) |
| Music clock / transport PODs | **rigMusicComponent** - DATA ONLY (`CMusicClock`, `CMusicTransport`) |
| Tween / LFO / binding PODs | **rigAnimComponent** - DATA ONLY (`CTween`, `CModLfo`, `CModBinding`) |
| Update/Draw systems over that data | **rigSystems** - CODE ONLY |
| 3D scene `.rig` codecs (`CMesh`, camera, light, material, …) | **rig3D** - CODE ONLY (GL-free; **rigComponent** data only) |
| GLES mesh present (`CCamera` + `CMesh`) | **rigRender3D** - CODE ONLY (depends on **rig3D**) |
| Wavefront OBJ / `CMesh` | **rigObj** - CODE / IO (tinyobjloader) |
| Assimp multi-format to `CMesh` | **rigAssimp** - CODE / IO, **leaf** (nothing depends on it; app opt-in) |
| Image-generation request PODs | **rigGenImageComponent** - DATA ONLY (`CGenImageJob`, `rig.genimage.request` + `.rig` codec) |
| Image-generation trunk + Hugging Face text / edit / fill | **rigGenImage** - CODE / IO (`IGenImageBackend`; `SGenImageTrigger`; libcurl + `HF_TOKEN`) |
| Local image generation (stable-diffusion.cpp `sd-cli`) | **rigStableDiffusion** - CODE / IO, **leaf** on **rigGenImage** (**Pi risk**) |
| LLM request PODs | **rigLlmComponent** - DATA ONLY (`CLlmModel`, `CLlmSession`, `rig.llm.*`) |
| Local LLM trunk (client, chat + tools, `ILlmBackend`) | **rigLlm** - CODE / IO, no ImGui |
| Local LLM (llama.cpp `llama-server`) | **rigLlama** - CODE / IO, **leaf** on **rigLlm** (**Pi risk**) |
| LLM chat dock | **rigLlmUi** - CODE (needs **rigImGui**) |
| OpenCV Raster bridge | **rigOpenCV** - CODE / IO, **leaf** (FetchContent `core`+`imgproc`; nothing depends on it) |
| Photograph height field + difference mesh | **rigShadey** - CODE, **leaf** on **rigImage** (fixed grid, 30 fps budget) |
| FGF print PODs | **rigPrintComponent** - DATA ONLY (`CPrint*`, `rig.print.*`) |
| Ginger CLI + Z compression | **rigSlice** - CODE / IO, **leaf**, desktop FGF (**Pi risk**) |
| Moonraker / Klipper | **rigMoonraker** - CODE / IO, **leaf** on **rigNet** + **rigPrintComponent** |
| OS web view | **rigWebView** - CODE, **leaf** (WebView2 on Windows; stub elsewhere) |
| Mesh edit TRS on selection | **rigMeshEdit** - CODE (needs **rigImGui**) |
| Properties / themes / fonts | **rigImGui** (catalog-driven Properties; style kit) |
| Project envelope PODs | **rigProjectComponent** - DATA ONLY (`CProject`, `CPage`, `FaceInsets`) |
| `.rig` document IO + host session | **rigProject** (document = portable `.rig`, or `.rigz` when files travel with it; this pack writes the JSON; project = host session) |
| Node graph PODs | **rigNodeComponent** |
| Node graph editor UI | **rigNodeEditor** |
| Color model, swatches, grey value / harmony / separation tools | **rigColorspace** - DATA + pure helpers |
| FBO layer compositor + masks | **rigCompositor** |
| XY oscilloscope | **rigScope** - CODE / IO leaf on **rigAudio** (`publishScopeLayer` + `XyScopeSynth`) |
| VST3 registry + host/export | **rigVst** - CODE / IO **leaf** on **rigAudio** (`VstRegistry`, `data/vst3/<pack>/`, optional Steinberg SDK; **GPL**; **Pi risk**) |
| Serial port + monitor | **rigSerial** - CODE / IO (`CSerial` / `rig.io.serial`; trunk for GRBL / Enttec) |
| TCP / WebSocket / UDP helpers | **rigNet** - CODE / IO (`TcpStream`, `WsClient`, `UdpSocket`; trunk for **rigGrbl** / **rigSacn**; `UdpSocket` MCU-portable) |
| DMX512 universe buffer | **rigDmx** - CODE / IO (trunk; host-free `DmxBuffer` + `IPack`; MCU-portable; no sockets, no USB) |
| sACN / E1.31 | **rigSacn** - CODE / IO (**leaf** on **rigDmx** + **rigNet**; TX/RX; MCU-portable) |
| Enttec USB PRO | **rigEnttec** - CODE / IO (**leaf** on **rigDmx** + **rigSerial**) |
| Register for inspector | `MEcs::registerComponent` + plain structs + `GetProperties()` |

Never put systems in data packs (`rigComponent`, `rigPlotComponent`, ...). Never put scene rendering (GL shaders/FBOs, `Compositor`, `SolidFillDrawer`, Clipper2/earcut tessellation, or `ImDrawList::AddCallback` / `PrimReserve` scene draws) in `*Ui` packs — CODE packs / SUDE `Draw` systems render to `IRenderer` or an FBO texture (`rigRender3D`, `rigPixel`, `rigCompositor`), and `*Ui` panels display that texture (`PresentImage.h`) with editor chrome on top. Never add unguarded `#include <imgui.h>` in non-UI packs — optional hooks use `#if defined(RIGKIT_HAS_RIGIMGUI)` (every pack publishes `RIGKIT_HAS_<UPPER_PACK_ID>=1` `PUBLIC` — e.g. `rigPainty` -> `RIGKIT_HAS_RIGPAINTY`, `rigImGui` -> `RIGKIT_HAS_RIGIMGUI` — via its `CMakeLists.txt` and `RigKitPacks.cmake`; no per-consumer `RIGFOO_HAS_BAR` aliases; `tools/check-invariants.sh` Gates D & H).

## Read order

1. [docs/contract/commandments.md](docs/contract/commandments.md) - Ten Commandments
2. [RigWorks](https://github.com/rigkid/RigWorks) - [honors](https://github.com/rigkid/RigWorks/blob/main/docs/honors.md) (grammar floor); then [docs/contract/README.md](docs/contract/README.md) (RigKit floor = SUDE + ECS), then [sude-loop.md](docs/contract/sude-loop.md), [rigkit.md](docs/contract/rigkit.md), [ui.md](docs/contract/ui.md), [seams.md](docs/contract/seams.md), [port-map.md](docs/contract/port-map.md), [pi-host.md](docs/contract/pi-host.md)
3. [docs/authoring.md](docs/authoring.md) - user coding surface
4. [docs/nodes.md](docs/nodes.md) - node graphs for artists (catalog + editor)
5. [docs/contributing.md](docs/contributing.md)
6. [docs/versioning.md](docs/versioning.md) - host SemVer (`cmake/VERSION`)
7. Task skill under [skills/](skills/)

## Where AI-facing content lives

RigWorks is vendored as a submodule at [docs/contract/RigWorks](docs/contract/RigWorks) - a plain clone of this repo gets the actual Contract files, not just links to another repo. Decision rule for a new rule, skill, or doc section:

- **Portable** (true for any Rig host, not only RigKit) - SUDE, ECS, UI, Terms, property datatypes, schema shapes. Add it to **RigWorks** (`docs/`, `skills/`); it is versioned once there and every fulfillment, including this repo's vendored copy, picks it up.
- **RigKit-specific** (this host's packs, pillar mapping, target ladder, `IMui` / `rigImGui` chrome, pack naming, build/rebuild habits) - stays in this repo's [`skills/`](skills/) and this file.

Do not restate a portable rule inside a RigKit skill - link to the vendored copy (`docs/contract/RigWorks/docs/...`) instead. RigKit's own short working copies under [docs/contract/](docs/contract/) restate the same rules with RigKit specifics folded in, for readers who only cloned this repo; keep both in sync when a rule changes upstream.

## Tool-specific folders are local, not shared

`.cursor/` and `.claude/` are gitignored on purpose - a specific AI tool's own project-discovery folder is that tool's local scaffolding, not repo content. `AGENTS.md` (this file) and [`skills/`](skills/) are the one tracked, tool-agnostic source; nothing about them depends on which AI tool a contributor runs.

If you are an agent whose tool needs its own project-level rule or skill folder to auto-discover this content (Cursor: `.cursor/rules/`, `.cursor/skills/<name>/SKILL.md`; Claude Code: `.claude/skills/<name>/SKILL.md`; others: check that tool's docs) and that folder is missing or stale, create it locally as thin pointer files into `skills/<name>/SKILL.md` (same frontmatter, one line linking to the source) - do not restate skill content in the pointer, and do not commit the folder. Re-derive it any time it looks out of date; it is disposable.

## Other hard invariants

- **No UI toolkit in `src/`** - UI via `IMui` (named surfaces); **rigImGui** is the default UI pack ([docs/contract/ui.md](docs/contract/ui.md)). Dock panels are `ImGuiPanel` + `MWindow` on **rigImGui**, not a host `I*`. Do not grow `IMui` with a panel factory. **Rig** (RigWorks) = entity/component POD + schemas you support; **RigKit** = SUDE + ECS (this host’s floor); **Rig + UI** when author chrome is attached. Rig = rules; RigKit packs = fulfillments. Host floor vs seams, and when to add an `I*`: [seams.md](docs/contract/seams.md).
- **Separate shader files (no inline GLSL strings in packs)** - pack shaders live as single-source portable `.glsl` files under `packs/<pack>/data/shaders/<pack>/` (deploying automatically to `<exeDir>/data/shaders/<pack>/`) and load via `rigkit::rendering::ShaderLibrary` (`loadPass` / `loadRawFile` + `fromCode`). Never add new inline `#version` or `R"GLSL(` shader strings in `packs/*/src/` (`tools/check-invariants.sh` Gate J + `tools/check-shaders.sh` ES 1.00 / GL 3.30 validator). Only core `src/rendering/OpenGLRenderer.cpp` keeps its tiny 2D fallback inline. See [docs/plan_shaders.md](docs/plan_shaders.md).
- **DRY + instanced** - one function owns one behavior (no copy-paste drawers). Before writing any 2D editor chrome, rulers, guides, pickers, or layer widgets, check the [rigImGui Shared Chrome Inventory](packs/rigImGui/README.md#shared-chrome-inventory). Scene / document / graph / selection live on ECS entities and components — no process-wide static for live scene data. `MSettings` chrome prefs are OK. [docs/contributing.md](docs/contributing.md#style-rules).
- **Format:** tabs, clang-format; exactly one blank line at EOF; `tools/format.*` on first-party code only - never `third_party/` (including pack vendored trees).
- **In-org packs:** Basics as submodules - `rigComponent`, `rigSystems`, `rigProject`, `rigImGui`. Optional packs: local clone or CPM at `app.json` **`ref`**. New pack scaffold: [`templates/rigTemplate`](templates/rigTemplate/) - initialize on **`main`** (`git init -b main`), never `master`. No runtime git update in the host - `tools/rigpack.py` (developer / configure-time pin manager) / `tools/publish-template` ([packs/README.md](packs/README.md#pinning)).
- **Fix shared code where it lives** (Commandment 7). A defect in `src/`, a pack, or a vendored tree (`packs/<pack>/third_party/`, a submodule) is fixed there and the app rebuilds against it; an app-side copy or workaround leaves the bug in every other RigKit app and forks the API. App-only behaviour still belongs in the app. Submodule: commit inside the submodule, then bump the pointer in the host; push both (pack CI runs from the pack repo). **No behavior demotion:** do not delete, weaken, or “callers must remember X” a documented contract to silence a compile/link error. Search for the same problem already solved (e.g. `Canvas` + `m_engine` for `window().samples`) and match that pattern; do not invent APIs that are not in the headers. If the type needs a host pointer or seam, add it where the type lives and wire callers. Detail: [rigkit-minimal](skills/rigkit-minimal/SKILL.md#no-behavior-demotion).
- **Never roll back or stash uncommitted work.** Multiple sibling product apps (`Relay`, `PaintPlotter`, `PixelPlotter`, `LeBeut_Bugs`, ...) and concurrent sessions share one `RigKit/` and `packs/` working tree. Never run `git checkout --`, `git restore`, `git reset`, `git clean`, `git stash` (`push`/`save`/`pop`/`drop`/`clear`), or `git submodule update` to clear "unrelated" or in-progress WIP changes without explicit user approval. If uncommitted WIP in `RigKit/` or a pack breaks your build, **stop and report it to the user** instead of stashing or reverting it. Detail: [rigkit-git-safety](skills/rigkit-git-safety/SKILL.md#working-tree--shared-repo-safety).
- **Namespaces:** `rig::` is the flat artist surface (`makeRect`, `setFill`) and has no sub-namespaces; the host and every pack live in `rigkit::<domain>` (lowercase or camelCase, internals spelled `detail`, no global namespaces). `tools/check-invariants.sh` Gate K. [docs/namespaces.md](docs/namespaces.md).
- **Naming:** host interfaces `I*` live in RigKit `src/`; managers `M*`; files match type names. Capability unit = **pack** (`packs/`, `pack.json`, `IPack` / `MPack`) - never “addon”. **One id:** spoken name = folder = `pack.json` `"name"` = `app.json` `"name"`. The CMake target matches that id for a product. An app whose parent folder is `examples/` builds as `example-<name>` unless the name already starts with `example-` or `example_` (`add_rigkit_application`), so a demo exe is never a bare short name. Product apps use a brand id (no `app-` / `example-` prefix). Survey [docs/packs_catalog.md](docs/packs_catalog.md) before scaffolding a new pack. Suffixes: `*Component` = data, `*Edit` = CODE ops, `*Ui` = IMui chrome (named after the engine or domain). New data packs use `*Component`. Shipped data packs that do not: `rigColorspace`, `rigComposition`. Code packs should ship an example; data packs do not need one. Historical `*Editor` ids stay. [packs/README.md](packs/README.md#naming). **Host** = runtime pillar; **Canvas** = render surface / FBO type. See [docs/apps_creating.md](docs/apps_creating.md).
- **UI text:** no emoji in UI or comments (IconFont ok in `rigImGui`). No unicode arrows in Markdown - write “to”, “then”, or “>” for menus ([rigkit-comments](skills/rigkit-comments/SKILL.md)).
- **Public API docs:** Doxygen-compatible tags (`@brief`, `@param`, `@return`, ...); usage first, and say what it does not do ([rigkit-comments](skills/rigkit-comments/SKILL.md)). Generate HTML: `cmake --build build --target docs` writes `build/docs/api/html/index.html`. **Next-year rule:** write as if someone reads this next year - never “day-one”, formerly, or rename archaeology.
- **One current API.** Public first-party names do not keep a forever shim. When a name moves, callers update; History records the replacement ([docs/contributing.md](docs/contributing.md#api-changes)).

## Project skills

| Skill | Use when |
|-------|----------|
| [rigkit-data](skills/rigkit-data/SKILL.md) | Components, properties, schemas, data vs code, **which pack owns a component** |
| [rigkit-contract](skills/rigkit-contract/SKILL.md) | SUDE-ECS-UI Contract, Host, IMui, host seams / `I*`, Pi/ESP32, packs |
| [rigkit-build](skills/rigkit-build/SKILL.md) | CMake, format, hooks, Pi verify, fast rebuild habits, **local CI before commit**, git commits (no trailers), **PRs against `main`** |
| [rigkit-minimal](skills/rigkit-minimal/SKILL.md) | Avoid over-build; data before code; Pi-light; rebuild-cheap; **no behavior demotion** on compile fixes |
| [rigkit-deslop](skills/rigkit-deslop/SKILL.md) | `deslop` / clean AI or migration leftovers; finish vs delete |
| [rigkit-comments](skills/rigkit-comments/SKILL.md) | Usage first, clear limits, Doxygen; first-party docs (next-year rule; no archaeology) |
| [rigkit-git-safety](skills/rigkit-git-safety/SKILL.md) | Secrets/PII/copyright checklist before staging, committing, or pushing |
| [rigkit-patent-flag](skills/rigkit-patent-flag/SKILL.md) | Agent judgment, not a gate: flag our own potentially patentable solutions to the user before they go public |

[`skills/`](skills/) is the one tracked source - same `SKILL.md` convention RigWorks uses and other AI coding tools already read, so pointing a new tool straight at `skills/` (or a custom path setting) needs no setup here. Tools that only auto-discover their own hidden folder (Cursor's `.cursor/skills/`, Claude Code's `.claude/skills/`) need a thin local pointer per skill there - gitignored, not part of this repo; see [Tool-specific folders are local, not shared](#tool-specific-folders-are-local-not-shared).
