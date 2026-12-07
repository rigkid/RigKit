# example-pixelEditor

Layered raster editor on **rigPixelPlotter** + **rigPixelPlotterUi**. Paint on overlay layers with Rig brush packs. File Open takes a still image (PNG, JPEG, BMP, TGA, GIF, HDR, PIC, PNM), a layered 8-bit RGB PSD via **rigPsd**, or a `.rig` document. Save writes `.rig`; Save As also offers PNG / JPG / BMP / TIFF (image picks export the composite and leave the document path alone). File > Export... is the same image path; Export PDF/X writes a single-page sheet via **rigPdfWrite**. Save PSD writes the layers. File New / Open open parallel documents via `MEcs::exchangeDocument` (one live world for Update/Draw; parked sessions keep their own `PixelDoc` + GPU).

The Pixel workspace starts with no document; File New / Open creates a document
window in the center. Layers lists the picture (a thumbnail of its pixels) under
any paint layers. Document lists the open documents and the live image's size,
mode, file, and colour profiles. Layers, Adjustments, Brushes, Colour, Document,
and Properties stay docked. Canvas, Resources, and Projection stay in the Windows
menu. The document is the picture - there is no separate Source panel.

## Colour / print

Document mode is RGB (default) or native CMYK8 (Colour panel > Document colour).
CMYK needs a Dest Output Profile; GPU paint stays RGB-only and is gated off in
CMYK docs (CPU paint + CMYK composite, RGB preview on screen). Soft-proof is
optional on RGB docs. Profiles come from [GitBruno/myProfiles](https://github.com/GitBruno/myProfiles)
deployed to `<exeDir>/data/icc/myProfiles` (CMake copies a sibling
`../myProfiles` checkout when present). Tokens: `srgb`, `display-p3`,
`pso-coated-v3`, `pso-uncoated-v3`. TIFF export embeds ICC; CMYK docs write
native CMYK TIFF. PNG/JPEG get iCCP / APP2 when a working RGB profile resolves.
`--smoke` skips CMYK ICC asserts when the profiles root is empty.

Tone adjustment layers (Layers > + or the fx button > Add adjustment layer:
Curves, Levels, Brightness/Contrast, Hue/Saturation) remap the stack below them
without touching linked files. Select or double-click an adjustment layer to
open the Adjustments dock - the only home for tone edits. Curves: channel combo
(Master / R/G/B or C/M/Y/K), ImPlot histogram underlay, and one `CurveEditor`.
Levels, Brightness/Contrast, and Hue/Saturation show their knobs there. Masks
and opacity gate the remap. The fx menu also holds layer styles (Color Overlay,
Stroke, Drop Shadow) for the selected paint/solid/group; it does not edit tone.

### Batch to `.rigz` smart objects (for Relay)

Tune Curves then Levels on one scan, Save as a recipe `.rig`. Batch every still
into its own `.rigz`: the package holds the recipe stack and packs the original
scan under `data/links/` (sidecar). Files in `--in` are never overwritten.
Place the `.rigz`s in the Relay picture book, type on them, then export PNG/PDF
from Relay:

```bash
./examples/example-pixelEditor/build/bin/example-pixelEditor \
  --recipe clean-scans.rig --in scans/ --out smarts/
```

## Build

```bash
cmake -S examples/example-pixelEditor -B examples/example-pixelEditor/build
cmake --build examples/example-pixelEditor/build --target example-pixelEditor
./examples/example-pixelEditor/build/bin/example-pixelEditor
./examples/example-pixelEditor/build/bin/example-pixelEditor --smoke
./examples/example-pixelEditor/build/bin/example-pixelEditor \
  --recipe path/to/recipe.rig --in scans/ --out smarts/
# writes smarts/<name>.rigz with data/links/<scan>
```

## Tools

The Select tool (V, black arrow) is the first button on the rail. Click a layer's pixels to
select it; drag moves that layer. It does not draw or drag a marquee. Rect,
ellipse, lasso, and wand share a flyout (hold or right-click) for that.
Move sits with Transform and drags a marquee already on the canvas.
Paint/eraser, fill (gradient + bucket), and shape (line / rect / ellipse)
share flyouts the same way. Gradient (G) drags FG to
BG as linear / radial / angular / diamond; bucket stays in the same flyout.
Shape (U) strokes with the brush size as thickness; Shift constrains. Crop (C)
stays alone; with a selection active it arms around that selection. Marquee
selection draws marching ants (outline), not a filled tint. Crop shows a box
you can move and resize by the corners. Type a proportion such as 3:1, or a
width and height in pixels. Enter or Apply commits it. Image > Rotate Canvas
90 CW/CCW (Ctrl+] / Ctrl+[) spins the whole document and swaps width/height;
Rotate Layer keeps canvas size. Undo covers paint, selection, layer move, paste, crop,
gradient, shape strokes, canvas/image size, and canvas rotate (64 MB byte
budget).

## Brushes

Load a folder that contains `brushes.json` (File-style dialog on the Brushes panel, or drop under `data/brushes/`). A brush `tipPath` PNG (relative to the pack folder) is honored on CPU and GPU, with rotation, scatter, flow, and angle jitter; a missing tip falls back to a procedural round.

## Generate (local or Hugging Face)

The **Generate** dock (Windows menu) places the PNG as a new overlay layer. Pick a
**Backend** (automatic prefers a working local engine) and optionally a **Model**; the
line under the combo says what really runs (`vulkan` and the GPU name, `cloud-https`, or
why the backend is unavailable). Modes:

- **Text to image**
- **Image to image** - current composite + prompt
- **Inpaint** - selection as mask (white = edit) + composite

Backends:

- **Stable Diffusion (local)** - **rigStableDiffusion**: a pinned `sd-cli` is deployed next to
  the exe at build time. Put checkpoints in the shared `diffusion` model folder
  (`%LOCALAPPDATA%\RigKit\models\diffusion` on Windows, or `$RIGKIT_MODELS_DIR/diffusion`).
- **Hugging Face (cloud)** - `FLUX.1-schnell` / `Kontext-dev` / `Fill-dev`. Set `HF_TOKEN`
  in the environment (Inference Providers permission); never written to prefs or `.rig`.
  About $0.003+ per image. Needs libcurl at build/run time (Pi: `libcurl4`).
  A token never makes the cloud the automatic choice over a working local engine.

When **rigColibri** is linked, Colibri also gets a confirmed `generate_image` tool (`mode`
0/1/2, optional `backend`, `model`, `steps`, `strength`) that submits the same job.
Midjourney is not supported (no public API).

## Packs

- **rigPixelComponent** - layer / canvas / brush POD
- **rigPixelPlotter** - PixelDoc, paint, PNG/JPG/BMP/TIFF export / PSD map
- **rigPixelPlotterUi** - docks (document windows, Layers, Adjustments, Brushes, Colour, Generate)
- **rigGenImage** - image-generation trunk and the Hugging Face cloud backend (libcurl, `HF_TOKEN`)
- **rigStableDiffusion** - local backend: stable-diffusion.cpp `sd-cli`, models from the shared store
- **rigColibri** - optional local agent; `generate_image` tool when GenImage is present
- **rigPsd** - layered 8-bit RGB IO
