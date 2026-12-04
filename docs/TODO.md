#TODO

Working list for RigKit. Fix shared defects in the pack that owns them ([Commandment 7](contract/commandments.md));
product apps (PaintPlotter, …) rebuild against the packs.

---

## Stamp pressure and overstamp calibration

Feature is usable (pressure curve, Pressure test, Overstamp test, smoke). Cleanup below is architecture / DRY from the post-land review.

### Done

- [x] `CStamp` pressure POD: `pressureFullMm` (signed), `pressureLightMm` (abs Max offset), `pressureMix`
- [x] JSON IO in `rigPlotComponent` `ToolSettingsIo` (abs Max, clamp vs Full)
- [x] `plot::stampPressZ` / `stampPressZForPath` / `stampPreviewOpacity` / `stampPressureTestLiftMm` in `ToolStampPressure.h`
- [x] G-code + toolpath 3D use `stampPressZForPath` (curve vs pinned `pathZOffsets`)
- [x] Tool panel: Full / Max offset, gradation ImGui table (Preview / Opacity / Pressure / Press mm / X)
- [x] **Pressure test** layer: 10x10, steps across, Full to Max lift per row, step 0 reload per row
- [x] **Overstamp test** layer: gradation×15;
rows = pad steps;
cols = 1..15× same - step restamp;
preview multiply - on - white - [x] * *Overstamp mix** layer : N×N;
cols = base step;
rows = base only then + last..+ step 1 - [x] `stamp_smoke`: pressure Z, pressure grid,
	overstamp coverage + mix -
		[x] PaintPlotter rebuilt so** Overstamp test** button shows(own line under Pressure test) -
		[x] * *Overstamp gradient makeup**(`CStamp::gradientMakeup`, 1 - based in JSON / panel)
	: base stamps are `gradation` (count is data, default 6),
gradient steps are data(default 10, Stamp 1 + 1 + 1 darkest to Stamp 6 lightest,
						max 3 presses in the default recipe only)
			.Stamp Grid dithers to combined multiply
		- on - white step opacities
	and queues every makeup press;
repeats land in successive loads.** Gradient test** sheet(one column per step, 3 rows) + editable
	makeup table in the Tool panel; `stamp_smoke` covers makeup targets, per-cell press queues, and the gradient sheet.

### High — DRY and seams

- [x] **FinderRegistry vs VectorDoc excess** — resolved: `PlotPipelineRegistry` threads `plot::StampExcessGrid` from VectorDoc into `runStampGrid`.
- [x] **importFile blast radius** — typed Plot IO APIs removed; `importFile` / `exportFile` / `can*` + leaf `setup()` registration. SVG / DXF / finders / processors / generators no longer hard deps of **rigPlotter**.
- [x] **Pass 2: peel G-code emit** — `PlotEmitRegistry` in **rigPlotComponent**; `rigGCode::setup` registers emit + snippet preview; `VectorDoc::exportGCode` / `PlotInjections` dispatch; hard `rigGCode` dep dropped from **rigPlotter**.
- [x] **PlotDoc to VectorDoc rename** — `PlotDoc` / `CPlotDoc` / `CPlotDocRef` to `VectorDoc` / `CVectorDoc` / `CVectorDocRef`; wire keys `VectorDoc` / `x.rigkit.vector_doc`. Pack remotes unchanged.
- [x] **PixelDoc format registry** — `PixelFormatRegistry` in **rigPixelPlotComponent**; still/PDF from **rigPixelPlotter** `setup()`, PSD from **rigPsd**; `importFile` / `exportFile` / `can*`. Keep `IPixelFeeder` for vector-into-pixel.

### Medium — StampGrid internals

- [x] **Shared cell / footprint setup** — `CalibGridLayout` / `makeCalibGridLayout` for pressure + overstamp (+ mix/stack/gradient). Pack: `rigPlotFinders`.
- [x] **Pad-load cycle DRY** — `runPadLoadCycles` (`PrefixThenDrain` blotter vs `FillThroughLightest` excess/redistribute). Pack: `rigPlotFinders`.
- [x] **Die outline once** — `ecs::stampFootprint` in **rigPlotComponent** (`StampFootprint.*`); finders + `drawStampDiePreview` call it.

### Low — helpers, tests, polish

- [ ] **`ToolStampPressure` rebuild cost** — header-only, wide fan-out (GCode, finders, plotter, Ui). Move bodies to `.cpp`;
keep declarations in `.h`.Pack : `rigPlotComponent`.-
	[] * *`stampPressureTestLiftMm` home** — calibration emit policy;
fine in component today,
	clearer next to `emitPressureTestGrid` if the header shrinks.-
		[] * *Clamp helper ** — Full /
			Max rules duplicated in
				Ui + `ToolSettingsIo`.One `clampStampPressure(CStamp&)`.Pack : `rigPlotComponent`.-
		[] * *Vocabulary ** — properties say “Pressure Light”;
Ui says “Max offset”.Align labels.-
	[] *
		*`stamp_smoke` `addStamp`** — duplicates internal `appendStampMark`.Call finders
		 API(or export a test - facing append) so footprint
		/ step / Z rules stay one place.Pack : `rigPlotter` tools
	+ maybe `rigPlotFinders`.-
	[] * *`CStamp::GetProperties`** — expose `pressureMix` / `gradation` only
		if inspector should edit them;
stamp Ui table already owns the happy path.-
	[] * *Blotter vs workzone**(future) — overstamp blotter is hardcoded `{
	-0.5 * cellW, 0.5 * cellH
}`. Only change if blotter should bind to a bed excess/clean zone like production burns.

### Leave alone (unless regressing)

- Pressure POD on `CStamp` + JSON
- Single Z authority (`stampPressZForPath`) for G-code and 3D
- Calibration emitters in **rigPlotFinders** (pad-load / `pathStampStep`), not `rigPlotGenerators`
- Pad Interval reload in `PlotInjections` on step 0
- Overstamp greedy + blotter schedule (domain logic, not a seam bug)
- ImGui only in `rigPlotterUi`

### Verify when touching this area

```text
cmake --build <app>/build --config Release --target stamp_smoke
#stamp_smoke … pressure_z = 1 pressure_grid = 1 overstamp_grid = 1
```

Rebuild the product exe (not only smoke) before UI checks. Stamp tool > Pressure > **Pressure test** / **Overstamp test**.

**Pi risk:** 10×10 sheets are cheap; keep blotter/scheduler off the hot Update path. **Rebuild risk:** prefer `.cpp` edits in finders/plotter over growing `ToolStampPressure.h` / `CStamp.h`.

---

## Pack examples and screenshots

Code packs should ship one teaching example. Data packs do not need one. Rules: [packs/README.md](../packs/README.md#pack-example-readme-screenshot).

A data pack id ends in `Component`. Shipped data packs that do not: **rigProject**, **rigColorspace**, **rigComposition**. Leave those ids. Do not add a host app to a data pack to clear this list. Demos already in a data pack (including `rigCadComponent/examples/cadCuboid` and `rigMusicComponent/examples/clock`, which have no screenshot) can stay.

`tools/check-invariants` fails only when a pack README embeds `preview.png` and that file is missing. Missing examples are not a gate. No placeholder images.

### README links a missing `img/preview.png`

None right now. Embeds for **rigSQLite** / **rigMarkdown** / **rigImage** were removed so the gate stays green; capture then restore the image line (section below).

### Example exists - capture `img/preview.png`

Real window, then `examples/<name>/img/preview.png`. Lead the pack README with `![preview](examples/<name>/img/preview.png)` once the file exists.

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

### No example yet

Prefer a thin app for a pack with a window. A headless pack can ship a smoke and skip the screenshot.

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
| rigAssetLib | Catalog smoke. No window;
**rigAssetUi **is the picture |

	## #Note only - trunk example already shows the wire

	| Pack | Note | | -- -- --| -- -- --| | rigSacn | `examples / sacn` is a note,
	not an app. `packs / rigDmx / examples / dmx` is the window | |
		rigEnttec | `examples / enttec` is a note,
	not an app.Same dmx demo |
