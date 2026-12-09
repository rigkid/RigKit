cmake_minimum_required(VERSION 3.19)
project(example-esp32 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Native self-test of the ESP32 sample. This is not a GLFW app and it does not
# call add_rigkit_application. The board image is PlatformIO (platformio.ini).

add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../../firmware/esp ${CMAKE_BINARY_DIR}/rigesp)

find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
	add_custom_target(example-esp32-pack
		COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_LIST_DIR}/scripts/pack_web.py
		WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
	)
	add_dependencies(rigesp example-esp32-pack)
endif()

add_executable(example-esp32 src/selftest.cpp)
target_link_libraries(example-esp32 PRIVATE rigesp)
set_target_properties(example-esp32 PROPERTIES
	RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

enable_testing()
add_test(NAME example-esp32 COMMAND example-esp32)

# Optional MCU-mode compile + loopback smoke for dual-target DMX/sACN packs
# when those optional packs are checked out locally (no rigkit engine linked).
set(_RIGKIT_PACKS_DIR "${CMAKE_CURRENT_LIST_DIR}/../../packs")
if(EXISTS "${_RIGKIT_PACKS_DIR}/rigSacn/CMakeLists.txt"
	AND EXISTS "${_RIGKIT_PACKS_DIR}/rigDmx/CMakeLists.txt"
	AND EXISTS "${_RIGKIT_PACKS_DIR}/rigNet/CMakeLists.txt")
	add_subdirectory("${_RIGKIT_PACKS_DIR}/rigSacn" "${CMAKE_BINARY_DIR}/packs/rigSacn")
	target_compile_definitions(rigDmx PUBLIC RIGKIT_MCU)
	target_compile_definitions(rigSacn PUBLIC RIGKIT_MCU)
	target_compile_definitions(rigNet PUBLIC RIGKIT_MCU)

	add_executable(example-esp32-dmx src/dmx_mcu_test.cpp)
	target_link_libraries(example-esp32-dmx PRIVATE rigSacn)
	target_compile_features(example-esp32-dmx PRIVATE cxx_std_17)
	set_target_properties(example-esp32-dmx PROPERTIES
		CXX_STANDARD 17
		CXX_STANDARD_REQUIRED ON
		RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
	)
	add_test(NAME example-esp32-dmx COMMAND example-esp32-dmx)
endif()
