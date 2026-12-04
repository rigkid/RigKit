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

## Near

Close enough to do next (ops or small code). Check off and delete the row when
done.

- [ ] **Pi pixel verify** — arm64 build + run `example-pixelEditor` per
  [pi-host.md](contract/pi-host.md) (this weekend). Desktop ANGLE `--smoke`
  already green.
- [ ] **Capture pack screenshots** — when a display is available, shoot
  `examples/<name>/img/preview.png` for **rigSQLite**, **rigMarkdown**,
  **rigImage**, then restore the README `![preview]` embeds (see table
  below).
- [ ] **Multi-folder shader library (`IsfShader.h` + `rigAssetLib`)** — replace
  the single `defaultIsfLibraryDir()` assumption with an ordered list of shader
  search paths persisted in `MSettings` (Preferences > Shaders), scanned by
  `rigPixelPlotter` (`scanIsfLibrary(dirs)`), `rigPixelPlotterUi`, and fed into
  `rigAssetLib::Catalog` roots in hosts like RigVJ so external banks (such as
  `RigVJ-Content` or personal shader folders) work directly without build-time
  copying. Keep it data + thin helpers (no new `MShader` manager). When hosts
  beyond `rigPixelPlotter` / RigVJ want the first-party ISF and Shadertoy set,
  split those artist shaders out of `rigPixelPlotter/data/isf/` into a thin
  **rigShaders** asset pack while keeping internal pipeline passes in
  `rigPixelPlotter/data/shaders/`.

## Other (no plan yet)

### Pack examples and screenshots

Code packs should ship one teaching example. Data packs do not need one. Rules:
[packs/README.md](../packs/README.md#pack-example-readme-screenshot).

A data pack id ends in `Component`. Shipped data packs that do not:
**rigProject**, **rigColorspace**, **rigComposition**. Leave those ids. Do not
add a host app to a data pack to clear this list. Demos already in a data pack
(including `rigCadComponent/examples/cadCuboid` and
`rigMusicComponent/examples/clock`, which have no screenshot) can stay.

`tools/check-invariants` fails only when a pack README embeds `preview.png` and
that file is missing. Missing examples are not a gate. No placeholder images.

#### README links a missing `img/preview.png`

None right now. Embeds for **rigSQLite** / **rigMarkdown** / **rigImage** were
removed so the gate stays green; capture then restore the image line (Near
above).

#### Example exists - capture `img/preview.png`

Real window, then `examples/<name>/img/preview.png`. Lead the pack README with
`![preview](examples/<name>/img/preview.png)` once the file exists.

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

#### No example yet

Prefer a thin app for a pack with a window. A headless pack can ship a smoke and
skip the screenshot.

| Pack | What to show |
|------|----------------|
| rigGenImage | `examples/genimage` CLI / `--smoke` (headless; screenshot optional) |
| rigDocumentShell | Viewer/Player chrome: File Open, skipped keys |
| rigPixelPlotterUi | Kit panels (product app is out-of-tree PixelPlotter) |
| rigAudioUi | Time ruler, clip lanes, sampler |
| rigAssetUi | Content browser (host owns the dock) |
| rigCast | App-to-app AV peer |
| rigSlice | Desktop FGF CLI / smoke (not a Pi GUI) |
| rigPsd | Smoke that reads and writes a layered RGB fixture. No window required |
| rigAssetLib | Catalog smoke. No window; **rigAssetUi** is the picture |

#### Note only - trunk example already shows the wire

| Pack | Note |
|------|------|
| rigSacn | `examples/sacn` is a note, not an app. `packs/rigDmx/examples/dmx` is the window |
| rigEnttec | `examples/enttec` is a note, not an app. Same dmx demo |
