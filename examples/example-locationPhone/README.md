# example-locationPhone (Pilot App 1)

Phone capture to verify dimensions to Gaussian splat to cabinet layout to commerce order.

Flow (target):

1. **Capture** (`rigCapture`) - AR room mesh on device; desktop smoke logs unavailable.
2. **Verify** (`rigBle`) - laser metre reading injected or read over BLE.
3. **Splat** (`rigSplat`) - present scanned room splats.
4. **Cabinets** (`rigCabinet`) - place units in the captured space.
5. **Order** (`rigHttp::submitOrder`) - POST `rig.commerce.*` order JSON when endpoint is live.

Fixture: `data/location-kitchen.rig` (kitchen BIM + commerce pilot).

SDK download / install (ARKit, ARCore, NDK, BLE, curl): [docs/mobile-vr-sdks.md](../../docs/mobile-vr-sdks.md).

```bash
cmake -S examples/example-locationPhone -B examples/example-locationPhone/build
cmake --build examples/example-locationPhone/build --target example-locationPhone
./examples/example-locationPhone/build/bin/example-locationPhone --smoke
```
