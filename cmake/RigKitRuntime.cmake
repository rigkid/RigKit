# rigkit_deploy_runtime - ship a pinned prebuilt engine next to an app, never compile it.
#
# A pack that drives an out-of-process engine (llama-server, sd-cli, ...) wraps this in its own
# `<pack>_deploy(<app_target>)`, picks the release asset for the platform, and passes the pin:
#
#   include("${RIGKIT_ROOT}/cmake/RigKitRuntime.cmake")
#   rigkit_deploy_runtime(${app_target}
#       NAME rigLlama VERSION b13042
#       URL https://github.com/.../llama-b13042-bin-win-vulkan-x64.zip
#       SHA256 <64 hex>
#       DEST llama/runtime
#       EXECUTABLES llama-server)
#
# Build time: download once into `<build>/tools/<NAME>-<VERSION>/`, verify SHA256, extract, then
# POST_BUILD copy to `$<TARGET_FILE_DIR>/data/<DEST>`. The pack finds its executable from
# rigkit::appPaths::getDataDir() at run time. Changing VERSION / URL / SHA256 re-downloads; an unchanged
# pin is a no-op. Does not build the engine and does not pick the GPU backend.
include_guard(GLOBAL)

# CACHE INTERNAL: the first include may run in a pack subdirectory scope, but the function below is
# called from an app scope, where a plain variable would be empty.
set(_RIGKIT_FETCH_ARCHIVE_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/RigKitFetchArchive.cmake" CACHE INTERNAL "")

function(rigkit_deploy_runtime app_target)
	cmake_parse_arguments(RT "" "NAME;VERSION;URL;SHA256;DEST" "EXECUTABLES" ${ARGN})
	foreach(_req NAME VERSION URL SHA256 DEST)
		if(NOT RT_${_req})
			message(FATAL_ERROR "rigkit_deploy_runtime: missing ${_req}")
		endif()
	endforeach()
	if(NOT TARGET ${app_target})
		message(WARNING "[${RT_NAME}] rigkit_deploy_runtime: unknown target ${app_target}")
		return()
	endif()

	get_filename_component(_asset "${RT_URL}" NAME)
	set(_cache_dir "${CMAKE_BINARY_DIR}/tools/${RT_NAME}-${RT_VERSION}")
	set(_cached "${_cache_dir}/${_asset}")
	set(_extract_dir "${_cache_dir}/runtime")
	set(_stamp "${_extract_dir}/.rigkit_extracted")
	set(_fetch_target "${RT_NAME}_runtime_fetch")

	if(NOT TARGET ${_fetch_target})
		add_custom_command(
			OUTPUT "${_cached}"
			COMMAND ${CMAKE_COMMAND} -DRT_MODE=download -DRT_NAME=${RT_NAME}
				-DRT_URL=${RT_URL} -DRT_SHA256=${RT_SHA256} "-DRT_OUT=${_cached}"
				-P "${_RIGKIT_FETCH_ARCHIVE_SCRIPT}"
			COMMENT "[${RT_NAME}] fetch ${_asset}"
			VERBATIM
		)
		add_custom_command(
			OUTPUT "${_stamp}"
			COMMAND ${CMAKE_COMMAND} -DRT_MODE=extract -DRT_NAME=${RT_NAME}
				"-DRT_ARCHIVE=${_cached}" "-DRT_DEST=${_extract_dir}"
				"-DRT_EXECUTABLES=${RT_EXECUTABLES}"
				-P "${_RIGKIT_FETCH_ARCHIVE_SCRIPT}"
			COMMAND ${CMAKE_COMMAND} -E touch "${_stamp}"
			DEPENDS "${_cached}"
			COMMENT "[${RT_NAME}] extract ${_asset}"
			VERBATIM
		)
		add_custom_target(${_fetch_target} DEPENDS "${_stamp}")
	endif()
	add_dependencies(${app_target} ${_fetch_target})

	add_custom_command(TARGET ${app_target} POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory
			"$<TARGET_FILE_DIR:${app_target}>/data/${RT_DEST}"
		COMMAND ${CMAKE_COMMAND} -E copy_directory
			"${_extract_dir}" "$<TARGET_FILE_DIR:${app_target}>/data/${RT_DEST}"
		COMMENT "[${RT_NAME}] deploy runtime next to ${app_target}"
		VERBATIM
	)
endfunction()
