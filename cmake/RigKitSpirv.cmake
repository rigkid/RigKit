# rigkit_compile_spirv - offline GLSL -> SPIR-V via glslangValidator (Vulkan SDK / PATH).
#
#   include("${RIGKIT_ROOT}/cmake/RigKitSpirv.cmake")
#   rigkit_compile_spirv(myApp
#       SHADERS
#         packs/rigVulkan/data/shaders/rigVulkan/point.vert.glsl
#         packs/rigVulkan/data/shaders/rigVulkan/point.frag.glsl
#       OUT_DIR $<TARGET_FILE_DIR:myApp>/data/shaders/rigVulkan)
#
# Each .vert.glsl / .frag.glsl (or .vert / .frag) becomes a sibling .spv next to the
# deployed GLSL under the app's data/shaders tree. ShaderLibrary loads those .spv
# files into ShaderSource::spirvVert / spirvFrag when present.
include_guard(GLOBAL)

function(rigkit_compile_spirv app_target)
	cmake_parse_arguments(SP "" "OUT_SUBDIR" "SHADERS" ${ARGN})
	if(NOT TARGET ${app_target})
		message(WARNING "[RigKitSpirv] unknown target ${app_target}")
		return()
	endif()
	if(NOT SP_SHADERS)
		message(WARNING "[RigKitSpirv] no SHADERS for ${app_target}")
		return()
	endif()
	if(NOT SP_OUT_SUBDIR)
		set(SP_OUT_SUBDIR "shaders")
	endif()

	find_program(_glslang NAMES glslangValidator
		HINTS
			"$ENV{VULKAN_SDK}/Bin"
			"$ENV{VULKAN_SDK}/bin"
			"C:/VulkanSDK/*/Bin"
	)
	if(NOT _glslang)
		message(STATUS "[RigKitSpirv] glslangValidator not found - skipping SPIR-V bake for ${app_target}")
		return()
	endif()

	set(_spv_outputs "")
	set(_spv_stamp_dir "${CMAKE_BINARY_DIR}/spirv/${app_target}")
	file(MAKE_DIRECTORY "${_spv_stamp_dir}")

	foreach(_src IN LISTS SP_SHADERS)
		if(IS_ABSOLUTE "${_src}")
			set(_abs "${_src}")
		else()
			set(_abs "${CMAKE_SOURCE_DIR}/${_src}")
			if(NOT EXISTS "${_abs}" AND DEFINED RIGKIT_ROOT)
				set(_abs "${RIGKIT_ROOT}/${_src}")
			endif()
		endif()
		if(NOT EXISTS "${_abs}")
			message(WARNING "[RigKitSpirv] missing shader ${_src}")
			continue()
		endif()
		get_filename_component(_name "${_abs}" NAME)
		# point.vert.glsl -> point.vert.spv ; point.frag.glsl -> point.frag.spv
		string(REGEX REPLACE "\\.glsl$" "" _stem "${_name}")
		string(REGEX REPLACE "\\.(vert|frag)$" ".\\1.spv" _spv_name "${_stem}")
		if(_spv_name STREQUAL _stem)
			set(_spv_name "${_stem}.spv")
		endif()
		set(_spv_out "${_spv_stamp_dir}/${_spv_name}")
		# Stage for glslang: vert vs frag
		set(_stage frag)
		if(_name MATCHES "\\.vert(\\.|$)" OR _stem MATCHES "\\.vert$")
			set(_stage vert)
		endif()
		add_custom_command(
			OUTPUT "${_spv_out}"
			COMMAND "${_glslang}" -V -S ${_stage} -o "${_spv_out}" "${_abs}"
			DEPENDS "${_abs}"
			COMMENT "[RigKitSpirv] ${_name} -> ${_spv_name}"
			VERBATIM
		)
		list(APPEND _spv_outputs "${_spv_out}")
	endforeach()

	if(NOT _spv_outputs)
		return()
	endif()

	set(_fetch_target "${app_target}_spirv")
	add_custom_target(${_fetch_target} DEPENDS ${_spv_outputs})
	add_dependencies(${app_target} ${_fetch_target})

	add_custom_command(TARGET ${app_target} POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E make_directory
			"$<TARGET_FILE_DIR:${app_target}>/data/${SP_OUT_SUBDIR}"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different
			${_spv_outputs}
			"$<TARGET_FILE_DIR:${app_target}>/data/${SP_OUT_SUBDIR}/"
		COMMENT "[RigKitSpirv] deploy .spv next to ${app_target}"
		VERBATIM
	)
endfunction()
