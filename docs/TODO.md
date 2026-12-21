# TODO

Working list for RigKit. Fix shared defects in the pack that owns them
([Commandment 7](contract/commandments.md)); product apps (PaintPlotter, …)
rebuild against the packs.

Long-form work lives in a `plan_*.md` file. Observations (not tasks):
[notes.md](notes.md).

## Plans

| Plan | Progress |
|------|----------|
| [plan_pack_public.md](plan_pack_public.md) | Living graduation waves — see plan for per-pack next actions |
| [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md) | Phases 1-5 + Workstream 4 GL migration landed; follow-ups open (ANGLE/Pi verify, optional RigVJ RasterFile switch) |
| [plan_view_textures.md](plan_view_textures.md) | Phases 1-5 landed on desktop (`rigCompositor` / `rigPixel` publish, blossom model target, compositor/particles/blossom/pixel examples + smokes). ANGLE/Pi verify still open. `SCanvas` stays unpublished (`Canvas` has no `TextureHandle`). |

Completed plans (kept for history, not tracked here): [plan_pbr_ibl.md](plan_pbr_ibl.md), [plan_shaders.md](plan_shaders.md) (Phases 1-5 + Gate J done; Phase 6 open — `rigShaders` asset pack, offline GLSL to SPIR-V for the **rigVulkan** leaf).

## Near

Close enough to do next (ops or small code). Delete the row when done.

- [ ] **Pi pixel verify** — arm64 build + run `example-pixelEditor` per
  [pi-host.md](contract/pi-host.md). Desktop ANGLE `--smoke` already green.
- [ ] **Capture pack screenshots** — shoot `examples/<name>/img/preview.png`
  for the packs in the table below, then lead each pack README with
  `![preview](examples/<name>/img/preview.png)`.

## Other (no plan yet)

### Pack examples and screenshots

Code packs should ship one teaching example. Data packs do not need one. Rules:
[packs/README.md](../packs/README.md#pack-example-readme-screenshot).

`tools/check-invariants` fails only when a pack README embeds `preview.png` and
that file is missing. Missing examples are not a gate. No placeholder images.

#### Example exists - capture `img/preview.png`

| Pack | Example |
|------|---------|
| rigSQLite | `examples/sqlite` |
| rigMarkdown | `examples/markdown` |
| rigImage | `examples/image` |
| rigAgentty | `examples/agenttyDemo` |
| rigAcp | `examples/acpDemo` |
| rigAbletonLink | `examples/link` |
| rigPdfWrite | `examples/pdf` |
| rigSolveSpace | `examples/distance` |
| rigImTui | `examples/imtui` |
| rigLayout | `examples/layout` |
| rigMidi | `examples/MidiEditor` |
| rigGenImage | `examples/example-gui` |
| rigPixelUi | `examples/example-pixelui` |

#### No example yet

| Pack | What to show |
|------|----------------|
| rigVst | `example-vstHost` registry + demoSine through Mixer |
| rigDocumentShell | Viewer/Player chrome: File Open, skipped keys |
| rigAudioUi | Time ruler, clip lanes, sampler |
| rigAssetUi | Content browser (host owns the dock) |
| rigCast | App-to-app AV peer |
| rigSlice | Desktop FGF CLI / smoke (not a Pi GUI) |
| rigAssetLib | Catalog smoke. No window; **rigAssetUi** is the picture |

#### Note only - trunk example already shows the wire

| Pack | Note |
|------|------|
| rigSacn | `examples/sacn` is a note, not an app. `packs/rigDmx/examples/dmx` is the window |
| rigEnttec | `examples/enttec` is a note, not an app. Same dmx demo |
