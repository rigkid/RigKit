# Pack public graduation

Living checklist for [packs/README.md](../packs/README.md) **Visibility**. Private until green pack CI, useful example (or data contract), and safe for outside clones; then public + [`docs/api/pack-remotes.txt`](api/pack-remotes.txt).

Score snapshot: **2026-12-14**. Re-score after each wave.

## Tiers

| Tier | Meaning | Next level |
|------|---------|------------|
| **far** | Missing CI and/or docs.yml and/or example (code) / LICENSE | Scaffold CI+docs from `templates/rigTemplate`; add example or confirm data; LICENSE |
| **near** | CI+README but missing example | Add `examples/example-<Name>` (or reclassify as data) |
| **close** | Structurally ready but private deps | Wait for trunk public, then re-score |
| **ready-red** | Checklist OK, CI red | Fix CI (token / apt / example path) |
| **ready-green** | CI green, public deps only | Enable Pages, flip public, add to `pack-remotes.txt` |
| **public-gap** | Already public, not in aggregate | Append remotes only |

## Shared blockers

1. Older pack `ci.yml` hard-fails without `RIGKIT_CI_TOKEN`. Host RigKit is public — use template warn + `secrets.RIGKIT_CI_TOKEN || github.token`. Private sibling deps still need a **repo** secret on GitHub Free.
2. Wayland apt gap (`wayland-scanner`) — install `libwayland-dev libwayland-bin libxkbcommon-dev`.
3. Docs deploy 404 until Pages source is **GitHub Actions** (one-time per remote).

## Waves

### Wave 0 — Shared infra

Sync private pack CI/docs to template patterns (optional token, wayland apt). Repo secrets where private deps remain.

### Wave 1 — Public gap + trunks

**1a public-gap:** closed.

**1b flip (manual, CI green @ HEAD):** see [Ready for you to make public](#ready-for-you-to-make-public-ci-green-2026-12-08).

### Wave 2 — Unblocked leaves

| After public | Graduate |
|--------------|----------|
| rigSerial | rigGrbl |
| rigPlotComponent | rigGCode, rigCompositor, rigPlotFinders, rigPlotProcessors, rigPlotGenerators; then rigVectorEditor (needs TrueType); then rigPainty |
| rigTrueType | rigImTui |
| rigColorspace | rigPdfWrite (already public) |
| rigNode + rigMusicComponent | rigAudio to rigDexed |

Graph note: **`rigNodeComponent`** / **`rigNodeEditor`** are already public + remotes. Private **`rigNode`** is the remaining Wave 1b graph id if anything still pins that repo.

### Wave 3 — Remaining READY isolates

`rigEthereum`, `rigManifold`, `rigOpenCV`, `rigPython`, `rigPixelComponent`, `rigSolveSpace`, `rigVaseRenderer` (+ Wave 1b still red: `rigPlotComponent`, `rigSQLite`). `rigTouch` / `rigAgentty` moved to ready-green flip list.

### Wave 4 — FAR / NEAR +1 tier

**FAR (scaffold CI+docs; public-deps potential):** `rigComposition`, `rigMusicComponent`, `rigPrintComponent`, `rigShowComponent`, `rigSimComponent`, `rigDmx`, `rigScreenCast`, `rigPdfRead`, `rigAtlas`, `rigVarFont`, `rigVideo`, `rigCast`, `rigSlice`, `rigAssetLib`.

**FAR (scaffold CI; wait on parents):** `rigFont`, `rigUfo`, `rigJolt`, `rigPhysics`, `rigEnttec`, `rigSacn`, `rigTrace`, `rigTraceUi`, `rigAudioUi`, `rigAssetUi`, `rigOpen303`, `rigMidi`.

### Wave 5 — Product stacks

`rigPlotter` to `rigPlotterUi` / `rigVectorUi` to `rigPixel` (+ `rigPixelFx` + `rigPixelUi`). Update catalog wording; host `pack-remotes.txt`.
**rigPlotter** hard deps are **rigPlotComponent** / **rigProject**; SVG, DXF, finders, processors, generators, and G-code emit are opt-in via format / pipeline / emit registries (no longer transitive).

## Per-pack next action (2026-12-08)

### public-gap

None open.

### READY-GREEN (manual flip)

| Pack | Next |
|------|------|
| rigSerial | Pages (Actions) to public to remotes — unlocks Grbl |
| rigTrueType | Pages to public to remotes — unlocks ImTui / VectorEditor |
| rigNode | Pages to public to remotes (legacy graph id; Component/Editor already public) |
| rigFontComponent | Pages to public to remotes (re-check CI after public `rigGui`) |
| rigBlend2D | Pages to public to remotes |
| rigMeshEdit | Pages to public to remotes (re-check CI after public `rigGui`) |
| rigMarkdown | Pages to public to remotes |
| rigJoystick | Pages to public to remotes |
| rigTouch | Pages to public to remotes |
| rigAgentty | Pages to public to remotes |
| rigGraphLayout | CI+docs scaffolded 2026-12-14 — flip when library CI green |
| rigLlmComponent | CI+docs scaffolded 2026-12-14 — flip when library CI green |
| rigAssetLib | CI fixed to `tools/ci` 2026-12-14 — flip when library CI green |
| rigVideo | Format + clang-format landed — flip when example CI green |

**Flipped public + remotes (2026-12-14):** `rigSimComponent`, `rigGenImageComponent`, `rigManifold`, `rigAssetLib`, `rigGraphLayout`, `rigLlmComponent`, `rigFontComponent`, `rigMeshEdit`, `rigVideo`, `rigPhysics`, `rigGenImage`, `rigSQLite`, `rigFont`, `rigLlm`, `rigLlmUi`, `rigJolt`, `rigUfo`, `rigLlama`, `rigColibri`, `rigStableDiffusion`, `rigPython`, `rigAudioUi`, `rigPotrace`, `rigTrace`, plus unblocking trunks `rigMusicComponent`, `rigAudio`, `rigTrueType`, `rigPlotComponent`, `rigVectorEditor`, `rigCompositor` (all CI green, Pages = GitHub Actions).

**Still private from the 2026-12-14 request list:**

| Pack | Blocker |
|------|---------|
| `rigTraceUi` | All deps public (`rigTrace`, `rigCompositor`, `rigPotrace`, `rigVectorEditor`), `1d5eb84` pushed; blocked on private-repo GitHub Actions billing/quota limit |
| `rigPainty` | Depends on `rigPlotter` (still private; `faba8da` pushed, blocked on private-repo GitHub Actions billing/quota limit) |

Host `docs/api/pack-remotes.txt` updated locally for the graduated remotes — commit on RigKit when ready.

Docs on these remotes fail at deploy with Pages 404 until Settings > Pages > Source = **GitHub Actions**. Private remotes cannot enable Pages on GitHub Free — flip public first.

### READY-RED

| Pack | Blocker |
|------|---------|
| rigPixelComponent | Style clang-format (local format + 0.3.0 bump in progress; push for CI) |
| rigPlotComponent | CI: `ninja: error: unknown target 'paths'` |
| rigSQLite | CI + docs build: bad `rigComponent` submodule ref |
| rigEthereum | Example build fail |
| rigManifold | Configure hero fail |
| rigPython | Build hero fail |
| rigSolveSpace | Configure hero fail |
| rigVaseRenderer | Example + smoke build fail |
| rigOpenCV | Zero workflow runs — trigger CI first |

### CLOSE

| Pack | Blocked on | Next |
|------|------------|------|
| rigGrbl | rigSerial | Wave 2 after Serial public |
| rigGCode | rigPlotComponent | Wave 2 |
| rigCompositor | rigPlotComponent | Wave 2 |
| rigPlotFinders | rigPlotComponent | Wave 2 |
| rigPlotProcessors | rigPlotComponent | Wave 2 |
| rigPlotGenerators | rigPlotComponent, rigVectorEditor | Wave 2 |
| rigVectorEditor | rigPlotComponent, rigTrueType | Wave 2 |
| rigPainty | plot + finders | Wave 2 |
| rigImTui | rigTrueType | Wave 2 |
| rigPdfWrite | — | Already public + remotes |
| rigAudio | rigNode, rigMusicComponent | Wave 2 after music |
| rigDexed | rigAudio | After audio |
| rigPlotter | plot family | Wave 5 |
| rigPlotterUi | plotter + grbl + … | Wave 5 |
| rigVectorUi | plotter + editor | Wave 5 |
| rigPixelFx | rigPixelComponent | Wave 5 |
| rigPixel | rigPixelComponent, rigPixelFx | Wave 5 |
| rigPixelUi | rigPixel, rigImGui | Wave 5 |

### NEAR / FAR

See Wave 4 list. Next level for each: add CI+docs (and example/LICENSE where noted); do not flip public until dep closure is public.

## Execution rules

- One wave at a time; systemic CI fixes go into the template then roll.
- No force-push.
- Visibility flip only after **CI success** on default branch; Docs/Pages may lag one commit.
- Skip `RigVJ` / `RigVJ-Content`.

## Ready for you to make public (CI green, 2026-12-08)

Flip these private remotes to **public**, then enable Pages (GitHub Actions). After each flip, append the pack to `docs/api/pack-remotes.txt` on RigKit (or ask the agent).

| Pack | Why first |
|------|-----------|
| rigSerial | I/O trunk — unlocks Grbl |
| rigTrueType | Font raster — unlocks ImTui |
| rigNode | Graph code (legacy id) |
| rigFontComponent | Font data |
| rigBlend2D | Blend2D leaf |
| rigMeshEdit | Mesh tools |
| rigMarkdown | Leaf |
| rigJoystick | Leaf |
| rigTouch | Leaf |
| rigAgentty | Leaf |

Already public and listed in `pack-remotes.txt`: basics + Wave 1a / earlier graduates including `rigAbletonLink`, `rigCadComponent`, `rigColorspace`, `rigDocumentShell`, `rigLayout`, `rigLayoutComponent`, `rigNetScan`, `rigPdfWrite`, `rigStoryComponent`, `rigNodeComponent`, `rigNodeEditor`, …

**Not ready yet (CI red / deeper fixes):** `rigPlotComponent`, `rigSQLite`, `rigPixelComponent` (until format push greens), remaining Wave 3 isolates, Wave 2 leaves until trunks above are public.
