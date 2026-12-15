# example-locationVr (Pilot App 2)

Desktop **Location VR Preview** for the kitchen fixture — BIM place data, floorplan dims, parametric cabinets, Gaussian splats, and optional Oculus Rift via OpenXR.

## Build

```bash
cmake -S examples/example-locationVr -B examples/example-locationVr/build
cmake --build examples/example-locationVr/build
```

## Run

```bash
./examples/example-locationVr/build/bin/example-locationVr
./examples/example-locationVr/build/bin/example-locationVr --smoke
```

`--smoke` initializes packs, prints `rigOpenXr::available()` and `rigVulkan::available()` (expected **false** without OpenXR / Vulkan SDK), and exits 0.

## Data

`data/location-kitchen.rig` is copied from `docs/fixtures/location-kitchen.rig` at configure/deploy time via the example `data/` tree.

## VR (Oculus Rift PC)

Use **rigOpenXr** with the Meta / Oculus OpenXR runtime and **rigVulkan** (`XR_KHR_vulkan_enable2`). Until those are linked on your machine, the app stays honest: desktop GL present via **rigGL**, no fake XR session.

Download / install: [docs/mobile-vr-sdks.md](../../docs/mobile-vr-sdks.md).
