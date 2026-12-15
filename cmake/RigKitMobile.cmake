# RigKitMobile.cmake
# Comments-only helper for Android NDK / iOS MoltenVK mobile hosts.
# Include from your SDL3 Android/iOS CMake project after RigKit is on CMAKE_MODULE_PATH.
#
# Typical flow:
#   set(RIGKIT_ROOT /path/to/RigKit)
#   include(${RIGKIT_ROOT}/cmake/RigKitMobile.cmake)
#   # Android:
#   #   set(ANDROID_STL c++_shared)
#   #   set(RIGKIT_GLES TRUE)  # Pi parity GLES path
#   # iOS:
#   #   find_package(MoltenVK) # or ship prebuilt via Xcode project
#   #   link RigKit with rigRendering + rigGL (GLES) or future rigVulkan leaf
#
# Pack hints:
#   rigTouch  - call injectContacts from SDL finger events
#   rigMobileUi - drawHud for floating HUD panels without ImGui
#   rigCapture - ARKit / ARCore on device only
#
# SDK download / install: https://github.com/rigkid/RigKit/blob/main/docs/mobile-vr-sdks.md
# See examples/example-mobileHost/README.md
