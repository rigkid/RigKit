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
| [plan_rendering_and_audiobus.md](plan_rendering_and_audiobus.md) | Phases 1-5 landed (`rigRendering` + `rigGL`, `RasterFile` in `rigImage`, `rigBlend2D` present, `rigAudioBus` in `rigAudio`); follow-up workstreams in progress |
| [plan_shaders.md](plan_shaders.md) | Phases 1-4 landed (`rigRendering::ShaderLibrary`, `rigGL` invalidation + last-good fallback, pack namespacing, Pi GLES2 ISF/LEDshows, multi-folder `RigVJ` library + `.rigz` bundling); Phase 5 pack migrations remaining |
| [plan_pbr_ibl.md](plan_pbr_ibl.md) | Phases 1-3 landed (shaders external, normals + `uNormalMatrix`, retained `SurfaceMeshCache`, SurfacePass split; `PostPass` deferred to Phase 6) |
| [plan_god_files.md](plan_god_files.md) | Planned — phased God-file splits across core submodules, `*Ui` packs, examples, and optional packs |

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
- [ ] **RigViewer Export to PDF** — opt-in **rigPdfWrite** leaf on [RigViewer](https://github.com/rigkid/RigViewer) (`File > Export PDF` over the live ECS pages via `pdf::writeFile`, likely wired alongside **rigDocumentShell** / **rigGui** once Viewer owns page documents). Future product work; [`examples/example-packTree`](../examples/example-packTree/) exercises the `.rig` to **rigPdfWrite** route in-tree.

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
| rigGenImage | `examples/example-gui` |
| rigPixelUi | `examples/example-pixelui` |

#### No example yet

Prefer a thin app for a pack with a window. A headless pack can ship a smoke and
skip the screenshot.

| Pack | What to show |
|------|----------------|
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
