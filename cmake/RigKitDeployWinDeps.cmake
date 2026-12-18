# RigKitDeployWinDeps.cmake
#
# POST_BUILD helper invoked by add_rigkit_application on Windows.
# Resolves non-system runtime DLL dependencies of APP_EXE (and transitive deps
# of already-deployed pack DLLs) and copies them next to the exe so build/bin/
# is self-contained when copied to another Windows PC.
#
# Usage (from add_custom_command POST_BUILD):
#   cmake -DAPP_EXE=<exe> [-DCOMPILER_BIN=<dir>] [-DOBJ_TOOL=<path>]
#         -P <RIGKIT_ROOT>/cmake/RigKitDeployWinDeps.cmake

if(POLICY CMP0207)
	cmake_policy(SET CMP0207 NEW)
endif()

if(NOT APP_EXE OR NOT EXISTS "${APP_EXE}")
	message(FATAL_ERROR "[RigKit] RigKitDeployWinDeps: APP_EXE missing: '${APP_EXE}'")
endif()

get_filename_component(_exe_dir "${APP_EXE}" DIRECTORY)
string(TOLOWER "${_exe_dir}" _exe_dir_lower)

# -P script mode has no project() language context; tell CMake we are inspecting PE binaries.
set(CMAKE_GET_RUNTIME_DEPENDENCIES_PLATFORM "windows+pe")

if(OBJ_TOOL AND EXISTS "${OBJ_TOOL}")
	get_filename_component(_tool_name "${OBJ_TOOL}" NAME_WE)
	string(TOLOWER "${_tool_name}" _tool_name_lower)
	if(_tool_name_lower MATCHES "objdump")
		set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "objdump")
		set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${OBJ_TOOL}")
	elseif(_tool_name_lower MATCHES "dumpbin")
		set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "dumpbin")
		set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${OBJ_TOOL}")
	endif()
else()
	find_program(_auto_tool NAMES objdump llvm-objdump dumpbin
		HINTS "${COMPILER_BIN}")
	if(NOT _auto_tool)
		message(WARNING "[RigKit] RigKitDeployWinDeps: no objdump/dumpbin found; skipping runtime DLL deploy")
		return()
	endif()
	get_filename_component(_tool_name "${_auto_tool}" NAME_WE)
	string(TOLOWER "${_tool_name}" _tool_name_lower)
	if(_tool_name_lower MATCHES "objdump")
		set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "objdump")
	else()
		set(CMAKE_GET_RUNTIME_DEPENDENCIES_TOOL "dumpbin")
	endif()
	set(CMAKE_GET_RUNTIME_DEPENDENCIES_COMMAND "${_auto_tool}")
endif()

set(_search_dirs "${_exe_dir}")
if(COMPILER_BIN AND EXISTS "${COMPILER_BIN}")
	list(APPEND _search_dirs "${COMPILER_BIN}")
endif()

file(GET_RUNTIME_DEPENDENCIES
	EXECUTABLES "${APP_EXE}"
	DIRECTORIES ${_search_dirs}
	RESOLVED_DEPENDENCIES_VAR _resolved
	UNRESOLVED_DEPENDENCIES_VAR _unresolved
	PRE_EXCLUDE_REGEXES
		"^[Aa][Pp][Ii]-[Mm][Ss]-[Ww][Ii][Nn]-.*"
		"^[Ee][Xx][Tt]-[Mm][Ss]-[Ww][Ii][Nn]-.*"
	POST_EXCLUDE_REGEXES
		".*[/\\\\][Ww][Ii][Nn][Dd][Oo][Ww][Ss][/\\\\].*"
)

set(_copied_count 0)
foreach(_dep IN LISTS _resolved)
	get_filename_component(_dep_dir "${_dep}" DIRECTORY)
	get_filename_component(_dep_name "${_dep}" NAME)
	string(TOLOWER "${_dep_dir}" _dep_dir_lower)
	if(_dep_dir_lower STREQUAL _exe_dir_lower)
		continue()
	endif()
	execute_process(
		COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_dep}" "${_exe_dir}/${_dep_name}"
		RESULT_VARIABLE _rc
	)
	if(NOT _rc EQUAL 0)
		message(FATAL_ERROR "[RigKit] RigKitDeployWinDeps: failed to copy ${_dep} -> ${_exe_dir}/${_dep_name}")
	endif()
	math(EXPR _copied_count "${_copied_count} + 1")
endforeach()

if(_unresolved)
	message(WARNING "[RigKit] RigKitDeployWinDeps: unresolved runtime DLLs for ${APP_EXE}: ${_unresolved}")
endif()
