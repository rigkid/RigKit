# Raspberry Pi - minimum full host

Per Contract + Host vision, **Raspberry Pi is the floor for a Rig + UI fulfillment** (host + UI, usually `rigImGui`, + Draw path). Show mode may run **Rig** only (no UI). If it does not run here, it is not the floor.

**Agent / contributor gate:** before finishing a change, ask (1) will this compile on Pi? (2) will this run smoothly on Pi? See [AGENTS.md](../../AGENTS.md).

## Reference hardware (RigKit floor board)

| Piece | Floor choice |
|-------|----------------|
| Board | **Raspberry Pi 5** (arm64 / Raspberry Pi OS 64-bit) |
| Display / GL | Native **GLES2** (never ANGLE on device) |
| Cooling | Active cooler recommended for long Update/Draw installs |
| AI accelerator | **AI HAT+ 2** (Hailo-10H, 40 TOPS INT4, 8 GB on-board RAM) on Pi 5 PCIe. Legacy vision-only: original **AI HAT+** (Hailo-8L / Hailo-8) |

Older Pis may still build; they are not the product floor. Design cost, memory, and optional packs against **Pi 5 + AI HAT+ 2**. Original AI HAT+ (8L/8) remains a supported vision-only target.

### AI HAT+ / HAT+ 2 (Hailo) - what is in / out

Full dual-lane architecture (vision vs local LLM, HEF arch rules, GPU matrix): [ai-lanes.md](ai-lanes.md).

- **In (host floor, primary):** **AI HAT+ 2** (Hailo-10H). Board boots with `hailo-h10-all`, Hailo shows up under Raspberry Pi OS, camera / vision demos can use the NPU, and GenAI (`hailo-ollama`) can run LLMs from the 8 GB on-board RAM. RigKit GLES show/author still must stay smooth with the HAT fitted (PCIe + thermals).
- **In (legacy vision):** original **AI HAT+** (Hailo-8L / Hailo-8) with `hailo-all`. Vision only - no LLM lane. The two OS package sets cannot coexist; verify rows name which HAT they ran on.
- **In (vision CODE leaves + data):** **rigVisionComponent** holds `rig.vision.*` request PODs and `.rig` codecs; **rigHailo** (`packs/rigHailo`) implements HEF arch validation, async HailoRT pose/detect inference, CPU pre/post, and optional **rigNodeBus** `PoseBus` publishing (pending on-board Pi verify); **rigOnnx** (`packs/rigOnnx`) is the peer ONNX Runtime CPU leaf (`.onnx` from the shared `vision/` store, runs on Pi 5 arm64 even without a HAT). A **leaf** **rigHailoGenAI** (`hailo-ollama` REST for Pi LLM) is planned later. Survey [packs_catalog.md](../packs_catalog.md) before scaffolding; do not invent a second scene graph.
- **Out (today):** no Pi LLM Hailo leaf (`rigHailoGenAI`) ships yet. **rigColibri** / Colibri GGUF MoE does **not** run on any Hailo HAT - it stays its own desktop/CPU runtime (**Pi risk**, opt-in, keep off lean show installs). Pi 5 VideoCore Vulkan for Colibri is unverified and out until logged in this doc.
- **No fake stubs:** do not ship a Hailo path that pretends to work. Reserving docs / POD / draft RigWorks schemas is fine; UI and fulfillments expose only what runs.

## Requirements

- Build RigKit (`rigkit` library + examples) on Raspberry Pi OS (**arm64** on Pi 5).
- GL ES path: RigKit selects `glad` GLES2 on non-Apple `arm` / `aarch64` (Raspberry Pi). macOS stays desktop OpenGL 4.1 (see `RigKitEngine` init).
- At least one example (`examples/oscHost`) runs in **show** and **author** modes on the floor board.
- Long-running Update/Draw loop suitable for media installs (with AI HAT+ fitted when the install uses it).

## Verify (on device)

```bash
git clone --recursive <rigkit-repo> && cd rigkit
cmake -S examples/oscHost -B examples/oscHost/build -DCMAKE_BUILD_TYPE=Release
cmake --build examples/oscHost/build -j$(nproc) --target example-oscHost
./examples/oscHost/build/bin/example-oscHost --show
# Ctrl+C / close window; then try author mode:
./examples/oscHost/build/bin/example-oscHost --author
# UDP OSC loopback (rigOsc):
./examples/oscHost/build/bin/example-oscHost --smoke-osc
```

Until the floor board is on the desk, desktop build of `examples/oscHost` is the integration smoke test - not a free pass for desktop-only cost or Hailo assumptions. AI lane gates: [ai-lanes.md](ai-lanes.md).

### PixelPlotter (out-of-tree product host)

Sibling checkout. GLES paths already exist. Default Pi images should leave FFmpeg and AirPlay optional / off.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc) --target pixelplotter
./build/bin/pixelplotter --show
./build/bin/pixelplotter --author
./build/bin/pixelplotter --smoke
```

Desktop `--smoke` is not a Pi pass. Fill the verify-log row only when a board runs `--show`, `--author`, and `--smoke`.

### Plot pack family (optional product path)

Integration app: `packs/rigPlotter/examples/plot`. Plot code packs should have a thin example under `packs/<pack>/examples/<name>/` (README screenshot when the window is the picture). Data packs in the family do not need one. Headless unit smokes live under each pack’s `tools/*_smoke.cpp` and build with the plot tree (`plot_unit_smokes` target).

```bash
cmake -S packs/rigPlotter/examples/plot -B packs/rigPlotter/examples/plot/build -DCMAKE_BUILD_TYPE=Release
cmake --build packs/rigPlotter/examples/plot/build -j$(nproc) --target plot plot_unit_smokes
# Run smokes (paths next to the build tree; names are paths_smoke, svg_smoke, ...):
find packs/rigPlotter/examples/plot/build -type f -name '*_smoke' -executable -print -exec {} \;
./packs/rigPlotter/examples/plot/build/bin/plot
# Per-pack example (example):
cmake -S packs/rigSvg/examples/svg -B packs/rigSvg/examples/svg/build
cmake --build packs/rigSvg/examples/svg/build --target svg
```

Out-of-tree PaintPlotter uses the same packs; verify with its own CMake tree when shipping installs. `rigPotrace` vendors Potrace (**GPL-2.0-or-later**) - keep that license in the product binary notice when linked. ANGLE is never required on Pi (native GLES).

## Verify log

| Date | Board | OS | Build | `--show` / smokes | `--author` / UI | Notes |
|------|-------|-----|-------|-------------------|-----------------|-------|
| _pending_ | Pi 5 + AI HAT+ 2 | Pi OS arm64 | | | | Floor board: `examples/oscHost` `--show` / `--author` |
| _pending_ | Pi 5 + AI HAT+ 2 | Pi OS arm64 | | | | Confirm Hailo-10H present (`hailortcli fw-control identify`); `hailo-h10-all` installed; no RigKit Hailo CODE pack required for this row |
| _pending_ | Pi 5 + AI HAT+ 2 | Pi OS arm64 | | | | **rigHailo**: `packs/rigHailo/examples/hailo` `hailo_smoke` + `example-hailo --camera 0 --task pose --hef <h10h.hef>` |
| _pending_ | Pi 5 + AI HAT+ (8L/8) | Pi OS arm64 | | | | Legacy vision: identify reports HAILO8L or HAILO8; `rigHailo` runs `8l` HEF and rejects `10h` HEF; LLM leaves unavailable |
| _pending_ | Pi 5 (no HAT required) | Pi OS arm64 | | | | **rigOnnx**: `packs/rigOnnx/examples/onnx` `onnx_smoke` + `example-onnx --smoke-onnx` (CPU ONNX Runtime arm64) |
| _pending_ | | | | | | PixelPlotter `--show` / `--author` / `--smoke` — **blocked on hardware** |
| 2026-08-02 | - | desktop interim | OK | all `*_smoke` OK (Win) | PaintPlotter + `plot` rebuilt | **Pi blocked on hardware** this session - run plot family checklist above on arm64 when a board is available; do not treat desktop as a Pi pass |
| 2026-08-02 | - | desktop interim | OK | + gcode_import / contours / maze / toolpath3d smokes | Toolpath 3D Kit panel | v2 software closed (import + 20 finders + Toolpath 3D). **Pi/Grbl still blocked on hardware** |
| 2026-08-02 | - | desktop interim | - | - | PaintPlotter 1.0.0 ship bar | Live preview + envelope soft-check + LICENSE/NOTICE. **Pi/Grbl still blocked on hardware** |
| 2026-08-02 | - | desktop interim | - | + bezier_edit_smoke | Full bed bezier overlay | Main-viewport Direct Select / handles / Pen add-delete. **Pi/Grbl still blocked on hardware** |
| _pending_ | | | | | | Real Grbl soak (short job + Soft Reset / Unlock) - **blocked on controller** |

## Desktop GLES parity (ANGLE)


Optional: on **non-ARM** desktops, configure with `-DRIGKIT_USE_ANGLE=ON` (and `RIGKIT_ANGLE_ROOT` or vcpkg `angle`) so authoring can exercise an ES2 path closer to Pi. **Do not** enable ANGLE on Pi - CMake will error. Default desktop builds remain OpenGL; Pi builds always use native GLES.

## CI note

Where GitHub runners lack Pi hardware, treat this doc as the checklist and run the same CMake configure for `aarch64` cross or native self-hosted runners when available. Optional ANGLE job (`angle-gles` in `.github/workflows/ci.yml`): configure with `RIGKIT_USE_ANGLE=ON` only when `RIGKIT_ANGLE_ROOT` points at a prebuilt drop on the runner; skips otherwise (not required for merge). Never enable on ARM.
