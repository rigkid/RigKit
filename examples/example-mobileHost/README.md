# example-mobileHost

Phase 4 desktop smoke shell for SDL3 mobile hosts.

Full Android/iOS projects belong in your app repo. This example documents layout and provides:

- `cmake/mobile/RigKitMobileHost.cmake` stub (under RigKit `cmake/mobile/`)
- Desktop GLFW run exercising `rigTouch::injectContacts` with a synthetic two-finger pinch

SDK downloads (SDL3, NDK, MoltenVK, ARKit/ARCore): [docs/mobile-vr-sdks.md](../../docs/mobile-vr-sdks.md).

## SDL3 Android / iOS layout (sketch)

```
your-mobile-app/
  CMakeLists.txt          # includes RigKitMobileHost.cmake
  src/main.cpp            # SDL_main, rigTouch inject, RigKitEngine
  app.json                # same pack pins as this example
  android/ or ios/        # platform project (not in-tree - too heavy for RigKit CI)
```

## Build (desktop smoke)

```bash
cmake -S examples/example-mobileHost -B examples/example-mobileHost/build
cmake --build examples/example-mobileHost/build --target example-mobileHost
./examples/example-mobileHost/build/bin/example-mobileHost --smoke
```
