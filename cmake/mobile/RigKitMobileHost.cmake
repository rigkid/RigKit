# RigKitMobileHost.cmake
# Stub for SDL3 Android / iOS shell linking RigKit as a static lib.
#
# set(RIGKIT_ROOT ...)
# add_subdirectory(${RIGKIT_ROOT} ${CMAKE_BINARY_DIR}/rigkit)
# add_rigkit_application(SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR})
#
# JNI / SDL_main:
#   - Feed SDL_FINGER* into rigTouch::injectContacts each frame
#   - Call engine Update / Draw from SDL event loop
#
# Data deploy: POST_BUILD from add_rigkit_application copies packs + app data next to .so / apk assets bridge
# SDK download / install: https://github.com/rigkid/RigKit/blob/main/docs/mobile-vr-sdks.md
