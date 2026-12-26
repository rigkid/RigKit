# Includes and umbrella headers

## Umbrella headers

Host:

- `core/U_core.h` - core types (`RigKitEngine`, `IApp`, pack host, ...)
- `rendering/U_rendering.h` - rendering managers / registries
- `ecs` components and `MEcs` - include from `ecs/` as needed

Packs (`packs/<id>/src/U_<id>.h`, or pack root for **rigBlend2D**):

- `U_<id>.h` lists that pack's public first-party headers, including `rigX.h` when the pack has an `IPack` entry.
- It does not replace leaf headers. Pack sources, other packs, and hot TUs include the specific file they use (`CTransform.h`, `Mui.h`, `CPaths.h`).
- It lists **this pack only**. A leaf umbrella does not include its trunk umbrella. An app that wants both surfaces includes both (`U_rigPlotComponent.h` and `U_rigPlotter.h`).
- Trunks and leaves both ship an umbrella. Trunk vs leaf is a `pack.json` dependency role, not an include role. An app may depend on a trunk alone.
- Artist helpers stay separate: `rig.h` (create + sketch), `rig/pages.h`, `rig/cad.h`, `rig/show.h`. `U_rigComponent.h` does not replace `rig.h`.
- MCU dual-target packs (**rigEspnow**, **rigNet**, **rigDmx**, **rigSacn**): the umbrella lists host-free cores only (`DmxBuffer.h`, `EspNow.h`, ...). Desktop `rigX.h` stays the `IPack` adapter.
- Skip `*Internal.h` and non-surface embed APIs.

UI lives in the `rigImGui` pack, not under `src/ui/`. Do not include Dear ImGui from host core.

```cpp
#include "core/U_core.h"
#include "rendering/U_rendering.h"
#include "U_rigComponent.h"
#include "rig.h"
```

Who includes `U_<id>.h`:

- App / example `.cpp` may include it for each pack the app uses.
- Pack `.h` and pack `.cpp` never include any `U_*.h`.
- Do not put a heavy pack umbrella (`U_rigImGui.h`, `U_rigPixelFx.h`) on a widely included app header unless that header already pulls the same weight.

## Core vs packs

Packs may include host headers (`core/`, `ecs/`, `rendering/...`). Host `src/` must not include pack headers - that keeps the thin core and the `IMui` / ImGui boundary.

In app and example `.cpp` files, put host includes before pack includes:

```cpp
#include "core/RigKitEngine.h"
#include "core/pack/MPack.h"
#include "packs/rigComponent/src/rigComponent.h"
#include "packs/rigSystems/src/rigSystems.h"
```

`.clang-format` `IncludeCategories` sort quoted `"core|ecs|rendering/..."` ahead of `"packs/..."`, and `<imgui.h>` / `"imgui.h"` ahead of other `<>` so `imfilebrowser.h` stays after ImGui. `IncludeBlocks: Preserve` keeps blank-line groups (e.g. `"app.h"` alone above the rest). Short pack names from `pack.json` include paths (`"rig.h"`, `"Mui.h"`) are not path-classified - prefer repo-relative `packs/...` in host examples when order matters, or keep a blank line between host and pack blocks.

Include groups follow the clang-format categories above. Pack init order is each pack's `pack.json` `dependencies`, sorted by `initAll` ([packs_using.md](packs_using.md)).

## CMake include paths

The root `CMakeLists.txt` exposes `src/`, `src/core`, `src/core/pack`, `src/rendering`, `src/ecs`, and `src/core/canvas` on the `rigkit` target. Prefer project-root-relative includes (e.g. `#include "core/RigKitEngine.h"`).

Pack `include_paths` in `pack.json` expose that pack's `src/` (or documented extra roots). Short names (`"CTransform.h"`, `"U_rigComponent.h"`) resolve from those paths.

## Automatic tidy

Use **clang-format only** (`./tools/format.sh`, or format-on-save). It reorders includes; it does not add or delete them.

Install the hook once per clone: `./tools/install-hooks.sh` (on Windows, run from Git Bash). From the **host** that also copies the pack hook into every `packs/<name>` that is its own git repo. Pack commits never run the host hook (it skips `packs/`). New packs get `tools/` from [rigTemplate](../templates/rigTemplate/).

Do not run a second rewriter that deletes or alphabetizes the first include block. `tools/fix-includes.ps1` is retired - it dropped includes and put `<imfilebrowser.h>` before `<imgui.h>`. `tools/scan-includes.ps1` is report-only.

Headers must include what they use. A missing `#include` is worse than an extra one. CI style checks format; they do not strip includes.

## Best practices

- Add new public headers to the matching umbrella when one exists.
- Prefer forward declarations in headers; include umbrellas in `.cpp` files.
- Pack include paths come from each pack's `pack.json`.
- `tools/check-invariants.sh` Gate L requires a complete `U_<id>.h` on every pack that has public headers.
