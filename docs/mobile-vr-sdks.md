# Mobile / VR SDKs

Download and install guides for the optional SDKs behind **rigVulkan**, **rigOpenXr**, **rigCapture**, the SDL3 mobile host, and related leaves. Pilots stay honest without them: `available()` / `ready()` stay false and `--smoke` exits 0.

CMake stubs: [`cmake/RigKitMobile.cmake`](../cmake/RigKitMobile.cmake), [`cmake/mobile/RigKitMobileHost.cmake`](../cmake/mobile/RigKitMobileHost.cmake). In-tree shells: [`examples/example-mobileHost`](../examples/example-mobileHost/), [`examples/example-locationPhone`](../examples/example-locationPhone/), [`examples/example-locationVr`](../examples/example-locationVr/).

## Can we download them?

| SDK | Downloadable? | How |
|-----|---------------|-----|
| **Vulkan SDK** (LunarG) | Yes | Installer / package from LunarG |
| **MoltenVK** (iOS / macOS) | Yes | Bundled in macOS Vulkan SDK, or Khronos / CocoaPods |
| **OpenXR loader** | Yes | Khronos GitHub release or FetchContent |
| **Meta / Oculus OpenXR runtime** | Install app | Meta Quest Link / PC app; enable OpenXR runtime |
| **ARCore** (Android) | Yes | Google ARCore Android SDK zip / git clone |
| **ARKit** (iOS) | With Xcode | Part of Apple SDKs; no separate zip |
| **Android NDK + SDK** | Yes | Android Studio SDK Manager / `sdkmanager` |
| **SDL3** | Yes | GitHub release or FetchContent (product app) |
| **libcurl** | Yes | System package, vcpkg, or link when present |
| **BLE APIs** | Platform | CoreBluetooth / Android GATT - no extra SDK zip |
| **Splat trainer CLI** (Brush `brush_app`) | Yes | `rigsplattrain_deploy` pins Brush v0.3.0 (see below) |

Nothing here is required for desktop GLFW pilots. Without an SDK, packs compile and report unavailable.

## Quick matrix (which pack needs what)

| Pack / host | Define / signal | Needs |
|-------------|-----------------|-------|
| **rigVulkan** | `RIGKIT_HAS_VULKAN` | Vulkan SDK (+ MoltenVK on Apple) |
| **rigOpenXr** | `RIGKIT_HAS_OPENXR` | OpenXR loader + a runtime (Meta PC for Rift/Link) |
| **rigCapture** | device build | ARKit (iOS) or ARCore (Android) |
| **rigHttp** | `RIGKIT_HAS_LIBCURL` | libcurl |
| **rigBle** | device / radio | Platform BLE; desktop uses `injectReading` |
| **rigSplatTrain** | runtime under `<exeDir>/data/splat/runtime/` | Pinned Brush `brush_app` via `rigsplattrain_deploy` |
| SDL3 mobile host | product CMake | SDL3 + Android NDK or Xcode |

---

## Vulkan SDK (desktop + Pi prep)

**Pack:** **rigVulkan**. Target API: Vulkan **1.2+**.

### Download

1. Open [https://vulkan.lunarg.com/sdk/home](https://vulkan.lunarg.com/sdk/home).
2. Pick **Windows**, **Linux**, or **macOS** and download the current SDK installer / tarball.
3. Install. On Windows the installer typically sets `VULKAN_SDK` (e.g. `C:\VulkanSDK\1.x.y.z`).

### Verify

```bash
# After install; paths vary by OS
echo %VULKAN_SDK%          # Windows cmd
echo $VULKAN_SDK           # bash / Git Bash
glslangValidator --version # shader tools often ship with the SDK
```

CMake usually finds the SDK via `find_package(Vulkan)` when `VULKAN_SDK` is set or the loader is on the system path.

### Wire into RigKit

`packs/rigVulkan/CMakeLists.txt` calls `find_package(Vulkan)`. With `VULKAN_SDK` set (or LunarG defaults), it defines `RIGKIT_HAS_VULKAN` and links `Vulkan::Vulkan`. Optional `-DRIGVULKAN_REQUIRE_SDK=ON` fails configure if the SDK is missing.

SPIR-V bake: [`cmake/RigKitSpirv.cmake`](../cmake/RigKitSpirv.cmake) (`rigkit_register_spirv` in the pack, `rigkit_bake_pack_spirv` called by `add_rigkit_application`) bakes each linked pack's Vulkan GLSL (`#version 4xx`) into `.spv` at the same path under `<exe>/data/`. Portable ES 1.00 / GL 3.30 sources are translated and baked by [`tools/rigshaderc.py`](../tools/rigshaderc.py) into `<id>.vert.spv`, `<id>.frag.spv` and a `<id>.vk.json` layout manifest (uniform offsets, sampler bindings, attribute locations). `ShaderLibrary::loadPass` fills `ShaderSource::spirvVert` / `spirvFrag`. Committed `.spv` under `packs/rigVulkan/data/shaders/rigVulkan/` ship as a fallback when `glslangValidator` is missing.

`--smoke` gate (`example-vulkan`): VkDevice ready, baked-pass checks with pixel readback (`rigGL/blit`, `rigVulkan/point` as geometry pass and retained draw), a swapchain `blitToScreen` on a hidden window, then the app frame presented through **rigGL** (`downloadTarget`, then `uploadTexture`, then `blitToScreen`).

```bash
# Windows example — adjust the version folder to your install
export VULKAN_SDK=/c/VulkanSDK/1.4.363.1   # Git Bash
# PowerShell: $env:VULKAN_SDK = "C:\VulkanSDK\1.4.363.1"

cmake -S packs/rigVulkan/examples/example-vulkan -B packs/rigVulkan/examples/example-vulkan/build
cmake --build packs/rigVulkan/examples/example-vulkan/build --target example-vulkan
./packs/rigVulkan/examples/example-vulkan/build/bin/example-vulkan --smoke
```

Without the SDK, `VulkanBackend::ready()` stays false (intentional).

### Raspberry Pi

Use the Pi OS Vulkan stack (`libvulkan-dev`, Mesa V3DV) when present. Treat as **Pi risk** until present + Draw smoke is logged in [contract/pi-host.md](contract/pi-host.md). Do not assume desktop LunarG layout on arm64.

---

## MoltenVK (iOS / macOS)

**Pack:** **rigVulkan** on Apple platforms (Vulkan to Metal).

### Download options

1. **Preferred for Mac desktop:** install the **macOS Vulkan SDK** from [LunarG](https://vulkan.lunarg.com/sdk/home) (includes MoltenVK / related layers).
2. **iOS product apps:** ship MoltenVK via your Xcode project (Khronos [MoltenVK](https://github.com/KhronosGroup/MoltenVK) release, or CocoaPods / SPM as your app already does).
3. Point CMake / Xcode at the MoltenVK headers + `libMoltenVK` (see comments in [`cmake/RigKitMobile.cmake`](../cmake/RigKitMobile.cmake)).

KosmicKrisp (Vulkan-over-Metal in newer macOS SDKs) is separate from the RigKit MoltenVK path; stick to MoltenVK until a leaf explicitly supports another translator.

---

## OpenXR loader + Meta / Oculus runtime

**Pack:** **rigOpenXr** (depends on **rigVrComponent** + **rigVulkan** for the Vulkan swapchain path).

### Download the OpenXR SDK / loader

| Source | URL |
|--------|-----|
| Headers + loader (minimal) | [KhronosGroup/OpenXR-SDK](https://github.com/KhronosGroup/OpenXR-SDK) |
| Releases (tags + binaries) | [OpenXR-SDK releases](https://github.com/KhronosGroup/OpenXR-SDK/releases) |
| Full sources / samples | [KhronosGroup/OpenXR-SDK-Source](https://github.com/KhronosGroup/OpenXR-SDK-Source) |

Clone or FetchContent the **OpenXR-SDK** repo (pre-generated headers, fewer build deps):

```bash
git clone --depth 1 https://github.com/KhronosGroup/OpenXR-SDK.git
# or pin a release tag, e.g. release-1.1.x
```

Build the loader with CMake (see that repo’s `BUILDING.md`), or consume a prebuilt `openxr_loader` from the OpenXR-SDK-Source release assets.

### Install a runtime (Oculus Rift / Quest Link PC)

The loader alone is not enough. For Meta PC VR:

1. Install the [Meta Quest / Link PC app](https://www.meta.com/quest/setup/) (Oculus PC software).
2. Enable the **OpenXR Runtime** in the Meta / Oculus settings (or follow [Meta OpenXR native PC docs](https://developer.oculus.com/documentation/native/pc/dg-overview/)).
3. Confirm the active OpenXR runtime is Meta (Windows: Settings > Mixed reality / OpenXR, or Meta’s developer tools).

Without a runtime, `rigOpenXr::available()` stays false even if headers link.

### Wire into RigKit

`packs/rigOpenXr/CMakeLists.txt` calls `find_package(OpenXR)` (hints: `OpenXR_ROOT`, `OPENXR_SDK`, `VULKAN_SDK`). When found it defines `RIGKIT_HAS_OPENXR` and links the loader. Optional `-DRIGOPENXR_REQUIRE_SDK=ON` fails configure if missing.

At setup, `tryCreateRuntime` calls `xrCreateInstance` / `xrGetSystem`. Without a Meta / SteamVR OpenXR runtime those fail and `available()` stays false (honest). Vulkan swapchain session (`XR_KHR_vulkan_enable2`) stays deferred to the VR product host.

```bash
cmake -S packs/rigOpenXr/examples/example-openxr -B packs/rigOpenXr/examples/example-openxr/build
cmake --build packs/rigOpenXr/examples/example-openxr/build --target example-openxr
./packs/rigOpenXr/examples/example-openxr/build/bin/example-openxr --smoke

# Pilot shell
cmake -S examples/example-locationVr -B examples/example-locationVr/build
```

---

## Android NDK + ARCore

**Pack:** **rigCapture** (Android). Host: product SDL3 Android project.

### Download Android SDK / NDK

1. Install [Android Studio](https://developer.android.com/studio).
2. **SDK Manager** > SDK Tools: enable **NDK (Side by side)** and **CMake**.
3. Or CLI:

```bash
sdkmanager "ndk;27.0.12077973" "cmake;3.22.1" "platforms;android-34"
```

Set `ANDROID_NDK_ROOT` / use a Gradle/CMake Android toolchain as in your app repo. Include [`cmake/RigKitMobile.cmake`](../cmake/RigKitMobile.cmake) after RigKit is on the module path.

### Download ARCore SDK

| Source | URL |
|--------|-----|
| Google downloads (agree to terms) | [ARCore SDK Downloads](https://developers.google.com/ar/develop/downloads) |
| GitHub | [google-ar/arcore-android-sdk](https://github.com/google-ar/arcore-android-sdk) |
| NDK quickstart | [ARCore C quickstart](https://developers.google.com/ar/develop/c/quickstart) |

```bash
git clone https://github.com/google-ar/arcore-android-sdk.git
# or unzip the release asset from the downloads page / GitHub Releases
```

Device needs **Google Play Services for AR**. Emulator: install the x86 AR services APK from the same release notes.

Desktop builds of **rigCapture** stay `available() == false` by design.

---

## iOS + ARKit

**Pack:** **rigCapture** (iOS). Host: product Xcode / SDL3 iOS project.

### What to install

1. **Xcode** from the Mac App Store (includes iOS SDK + **ARKit** frameworks).
2. Apple Developer account for on-device runs (simulator AR is limited).
3. Link `ARKit.framework` / RealityKit as needed in the **app** target (not in RigKit `src/`).
4. For Vulkan present on iOS, also ship **MoltenVK** (above).

There is no separate “ARKit zip” — it ships with Xcode. **rigCapture** gates real session code behind `TARGET_OS_IPHONE`.

---

## SDL3 (mobile host)

In-tree **example-mobileHost** smokes touch injection on desktop GLFW. Full Android / iOS shells live in the **product** repo.

### Download

| Source | URL |
|--------|-----|
| Releases | [libsdl-org/SDL releases](https://github.com/libsdl-org/SDL/releases) |
| Source | [libsdl-org/SDL](https://github.com/libsdl-org/SDL) (SDL3 branch / tags) |

Prefer FetchContent or a pinned submodule in the app CMake (same spirit as other RigKit leaves). Feed `SDL_FINGER*` into `rigTouch::injectContacts` each frame; see [`examples/example-mobileHost/README.md`](../examples/example-mobileHost/README.md).

---

## libcurl (**rigHttp**)

Optional. Without it, `HttpClient::get` / `post` return false.

| Platform | Typical install |
|----------|-----------------|
| Windows | [vcpkg](https://vcpkg.io/) `curl`, or ship a static build |
| Linux / Pi | `sudo apt install libcurl4-openssl-dev` |
| macOS | Xcode CLT / Homebrew `curl` |

Define `RIGKIT_HAS_LIBCURL` when your app CMake links curl (pack README).

---

## BLE laser meter (**rigBle**)

No third-party SDK zip. Use platform Bluetooth LE:

- **iOS:** CoreBluetooth (Xcode)
- **Android:** `BluetoothGatt` / companion permissions in the app manifest
- **Desktop:** `LaserMeterClient::available()` is false; tests use `injectReading(metres)`

Verified dimensions compare BLE metres against floorplan / BIM PODs (`rig.bim.*`, `rig.sensor.*`).

---

## Local splat trainer (**rigSplatTrain**)

Local-only (no cloud). Pins [Brush](https://github.com/ArthurBrussee/brush) `brush_app` **v0.3.0** (Apache-2.0) via `cmake/FetchSplatTrain.cmake`, then `rigsplattrain_deploy(<app>)`, same SHA256 + POST_BUILD path as **rigLlama** / **rigStableDiffusion**.

Runtime land:

```text
<exeDir>/data/splat/runtime/brush_app[.exe]
```

| Platform | Download |
|----------|----------|
| Windows x64 | [brush-app-x86_64-pc-windows-msvc.zip](https://github.com/ArthurBrussee/brush/releases/download/v0.3.0/brush-app-x86_64-pc-windows-msvc.zip) |
| Linux x64 | [brush-app-x86_64-unknown-linux-gnu.tar.xz](https://github.com/ArthurBrussee/brush/releases/download/v0.3.0/brush-app-x86_64-unknown-linux-gnu.tar.xz) |
| macOS arm64 | [brush-app-aarch64-apple-darwin.tar.xz](https://github.com/ArthurBrussee/brush/releases/download/v0.3.0/brush-app-aarch64-apple-darwin.tar.xz) |
| Linux arm64 (Pi) | No upstream pin — copy your own build or leave `train()` unavailable |

App CMake (after `add_rigkit_application`):

```cmake
rigsplattrain_deploy(my-app-target)
# optional: -DRIGSPLATTRAIN_FETCH_RUNTIME=OFF to skip the download
```

Input: COLMAP or Nerfstudio dataset **directory**. Output: `.ply` (Brush native). Teaching example: `packs/rigSplatTrain/examples/example-splatTrain` (`--smoke` / `--train`).

---

## Desktop smoke without SDKs

These always work for CI / machines with no GPU SDKs:

```bash
cmake -S examples/example-locationVr -B examples/example-locationVr/build
cmake --build examples/example-locationVr/build --target example-locationVr
./examples/example-locationVr/build/bin/example-locationVr --smoke

cmake -S examples/example-locationPhone -B examples/example-locationPhone/build
cmake --build examples/example-locationPhone/build --target example-locationPhone
./examples/example-locationPhone/build/bin/example-locationPhone --smoke

cmake -S examples/example-mobileHost -B examples/example-mobileHost/build
cmake --build examples/example-mobileHost/build --target example-mobileHost
./examples/example-mobileHost/build/bin/example-mobileHost --smoke
```

Expect Vulkan / OpenXR / capture / BLE **unavailable** logs and exit code 0.

## Related

- [packs_catalog.md](packs_catalog.md) - pack roles
- [build_instructions.md](build_instructions.md) - core CMake + ANGLE
- [contract/pi-host.md](contract/pi-host.md) - Pi floor
- Pack READMEs: **rigVulkan**, **rigOpenXr**, **rigCapture**, **rigBle**, **rigHttp**, **rigSplatTrain**
