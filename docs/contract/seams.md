# Host seams

How this coded host stays open to apps that do not exist yet.

**RigWorks** is the portable agreement: schema ids, POD, SUDE / ECS / UI rules. Packs interoperate through those ids, not through a shared C++ API ([terms.md](RigWorks/docs/terms.md)).

**RigKit `src/`** is the reference live host. It has a **floor** (concrete runtime) and **seams** (`I*` plus register). Apps and packs are fulfillment. The host can finish; packs do not.

Unknown apps are new documents and packs. They register POD, systems, and named surfaces. They do not get a new vtable in `src/`.

## Floor vs seam

| Kind | What | Swap? |
|------|------|--------|
| **Floor** | `RigKitEngine`, `MEcs`, `MPack`, `MRendering`, `MCanvas`, `MSettings`, GLFW window, default `OpenGLRenderer` | No. EnTT vs ESP POD is a compile target, not a virtual base. |
| **Seam** | `IApp`, `IPack`, `IMui`, `IRenderer`, `ISettings` | Yes, or more than one fulfillment exists / is expected. |
| **Register** | `MEcs::registerComponent` / `registerSystem`, `MEcs::serializers()` (`project::addSerializer`), `RendererRegistry`, `registerUiChrome` | How packs add behavior without a virtual forest. `ComponentSerializerRegistry` lives on `MEcs` (`src/ecs/`); packs file codecs in `setup()` via `ecs->serializers()` with no `rigProject` lookup. |

`M*` stays (managers only). Do not add `IEngine`, `IEcs`, `IPackManager`, `IRendering`, `ICanvas`, `IInput`, or `IWindowing`. Wrapping the floor freezes it: the next real change becomes a breaking interface change.

**Host `I*` live in RigKit `src/`.** Pack fulfillment types do not wear a host `I*` badge. `ImGuiPanel` (dock panel base) and `MWindow` (dock registry manager) live in **rigImGui** — not host seams. `GLFWwindow*` on the engine is this host's OS window.

## Test for a new `I*`

Add a host interface only when **something else implements it, or a second fulfillment is a known next pack** (another chrome, another present backend). One implementor and no second in sight: keep it on the concrete type (`Mui`, `OpenGLRenderer`, a trunk pack).

Trunk-pack seams (`ISynth` on **rigAudio**, `ISimBackend` on **rigPhysics**) stay on the trunk pack. They are fulfillment talking to fulfillment.

## Seams

| Type | Role | Does not |
|------|------|----------|
| [`IApp`](../../src/core/IApp.h) | App SUDE hooks. Host owns `rigSetup` / `rigUpdate` / `rigDraw` / `rigExit`. | Own the registry or the window. |
| [`IPack`](../../src/core/pack/IPack.h) | Pack lifecycle + `onUiAttached`. Identity from `pack.json`. | Hold systems or portable components. |
| [`IMui`](../../src/core/IMui.h) | Optional author chrome. Detach for show / headless. | Include a UI toolkit. Own dock widgets. |
| [`IRenderer`](../../src/rendering/IRenderer.h) | 2D present. Default fulfillment is host OpenGL. **rigBlend2D** is the optional second. | Create a window or swap buffers. |
| [`ISettings`](../../src/core/ISettings.h) | JSON get/set blobs on engine, packs, managers. | Be the user-preferences registry (`MSettings` is). |
| [`ITextBackend`](../../src/rendering/ITextBackend.h) | Optional filled text for a present backend. | Outline stroking. |

`IApp` / `IPack` holding `RigKitEngine*` is the floor pointer, not a missing `IEngine`.

## Author chrome ownership

Document (`.rig` + POD + `rig.ui.*`) is the product. Every host keeps **SUDE** (Desktop/Pi, Show/Player, ESP subset). Chrome is optional fulfillment on top.

| Role | Floor | Author surface |
|------|-------|----------------|
| Show / Player | SUDE + present | None (`IMui` detached) |
| Desktop / Pi author | SUDE + ECS + `IRenderer` | Hold **`Mui*`** from **rigImGui** (`rigImGui::mui()`) |
| ESP | SUDE + POD | Browser over the document — not `IMui` / rigImGui |

**Engine stores `unique_ptr<IMui>`** for the desktop/Pi input/render loop and chrome swap. That is not the author programming surface. Author apps that link **rigImGui** hold `Mui*` (set after pack init; rebind in `onUiAttached` / `notifyUiAttached` after a chrome swap). Docks, `MWindow`, kerning, and layout builders go through that pointer — never `asMui(engine->getUiManager())`.

## `IMui` stays thin (loop/present seam; studio shell lives in `rigGui`)

Keep on `IMui` only what the engine loop and present packs need: `init` / `shutdown` / `handleInput` / `render`, `setRigKitEngine` / `getRigKitEngine`, `chromeId`, **named surface** visibility (`setWindowVisibility*` / `getAllWindowNames`), `progress`, and central-dock GL bed rect (`setDockPassthroughCentral` / `centralViewRect`).

Shared studio state — menus (`File` / `App` / `Edit` / `Image` / `Item` / `View` / `Export`), tool rail actions, named shortcuts, recent files, undo stack binding, edit mode, active document context (`ActiveContext`), workspace/dialog dispatch (`SurfaceRegistry`), canonical panel IDs (`PanelIds.h`), and pure layer stack descriptors (`LayerModel.h`) — lives in the toolkit-free **`rigGui`** pack (`GuiShell`, zero Dear ImGui / GL / GLFW). Fulfillments (`rigImGui`, `rigImTui`, and `rigWebUi` via `GuiJson`) share one engine-scoped `GuiShell` (`rigGui::ensureForEngine`), so ImGui / ImTui chrome swaps preserve commands and context with zero duplicated action storage.

Do **not** add `getWindowManager`, `createWindow`, typed dock panels, or studio menus back onto `IMui`. Do **not** register menu rows as fulfillment draw callbacks (`ImGui::MenuItem` inside a registrar lambda).

Keep on **`Mui`** (rigImGui) what assumes Dear ImGui: dock builders, `SlotPanel` / `registerPanelSlot` (`panel::kLayers`, `panel::kProperties`, `panel::kColor`, `panel::kBrushes`, ...), `LayerStack` chrome, file-browser thumbnails, chrome kerning, `addHostPanel`, preferences drawers, notifications, `ImGuiPanel` / `MWindow`, and viewport overlays. Author code uses `rigImGui::mui(engine)` or `guiShell(engine)`.

ESP keeps SUDE + POD; author UI is **web** over the same document ([example-esp32](../../examples/example-esp32)). It does not implement `IMui` or `ImGuiPanel`. `#ifdef RIGKIT_MCU` may strip desktop weight — it does not license a dock factory in `src/`.

## Present

`IRenderer` is the swappable Draw backend. Font packs attach through that seam (`ITextBackend`), not through `OpenGLRenderer*`. Install the backend on `IRenderer` (default no-op) or on `MRendering` so a second present does not force a font-pack rewrite. `Graphics` is the artist façade over `IRenderer`, not a second backend.

Renderers are registered by string id (`RendererId`, case-insensitive), not an enum, so a pack adds one without editing the host. The host names only its own default, `kRendererOpenGL` (`"opengl"`); each pack publishes its own constant (`kRendererBlend2D`). To add a renderer: implement `IRenderer` (return your id from `getId()`), call `RendererRegistry::instance().registerFactory(id, factory)` from the pack `init`, and `unregisterFactory(id)` from `cleanup`. `availableRendererIds()` lists what is registered.

The main renderer is hot-swappable. A pack, UI or key handler calls `MRendering::requestMainRenderer(id)`; the engine applies it between frames (`applyPendingRenderer`, before the clear), so a renderer is never torn down mid-frame. A failed swap keeps the old renderer. Anything holding a raw `IRenderer*` (a `Graphics`, a font pack) re-points from `MRendering::onRendererChanged`, as `rigVarFont` does for its text backend. Retained draw state (matrix stack, gradient, font, open path) is not carried across a swap.

## Unknown apps attach as data

A later tool is a document plus a pack, not a new host interface.

1. Name the POD fields. Register the component. [rigkit-data](../../skills/rigkit-data/SKILL.md).
2. Portable tool chrome is [`rig.ui.panel`](RigWorks/schemas/ui/panel.md) / `group` / `control` / `action` - controls bind `target` + `propertyKey`. Layout docks are fulfillment ([Rig UI](RigWorks/docs/ui.md)).
3. `IMui` shows and hides **named surfaces**. Properties already draws `GetProperties()` / `sProp`.
4. Custom `ImGuiPanel` subclasses (rigImGui only) are the exception for chrome that cannot be a bound field.

`CUiPanel` / `CUiGroup` / `CUiControl` / `CUiAction` live in **rigComponent**. **rigImGui** presents visible panels (`presentUiPanels`). Actions fire `SEvent` ids from `IApp::registerUIActions`. Unknown action ids stay hidden. Do not invent a parallel panel `I*` in `src/`. `examples/oscHost --author` ships a Look panel on the `look` entity.

## Later app

| App | Uses | Does not need |
|-----|------|----------------|
| Show / install | SUDE + `IRenderer`; no chrome | Dock API, `ImGuiPanel`, `Mui` |
| New author tool | `IApp` + POD + held `Mui*` + `rig.ui.*` | Rediscovery casts via `getUiManager()` |
| Portable-only chrome | `IMui` named surfaces / actions (no docks) | `Mui` / `ImGuiPanel` |
| ESP author | SUDE + POD + web over document | `IMui`, rigImGui |
| New present / font | `IRenderer` + `ITextBackend` | `OpenGLRenderer.h` |
| Domain not named yet | New `C*` in a data pack + register | A new host interface |

A different windowing stack is a different host that still speaks Rig documents. It does not belong as an `I*` under this GLFW floor.

See [commandments.md](commandments.md) 1, 8, 9; [ui.md](ui.md); [authoring.md](../authoring.md).
