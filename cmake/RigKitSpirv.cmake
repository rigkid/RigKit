# Offline GLSL -> SPIR-V for the rigVulkan leaf, via glslangValidator (Vulkan SDK / PATH).
#
# Usually nothing to write: a pack that ships Vulkan GLSL registers it once,
#
#   include("${RIGKIT_ROOT}/cmake/RigKitSpirv.cmake")
#   rigkit_register_spirv(rigVulkan SHADER_DIR "${CMAKE_CURRENT_LIST_DIR}/data/shaders/rigVulkan")
#
# and `add_rigkit_application` bakes every registered shader of every linked pack and deploys
# the `.spv` next to the exe at the same path as the pack's `data/` tree. `ShaderLibrary` loads
# `<id>.vert.spv` / `<id>.frag.spv` into ShaderSource::spirvVert / spirvFrag.
#
# Two kinds of source are baked:
#   * Vulkan GLSL: a `*.vert.glsl` / `*.frag.glsl` whose first code line is `#version 4xx`
#     (`layout(location=..)`, push constants, no loose uniforms). Compiled as written.
#   * Portable GLSL: the ES 1.00 / GL 3.30 sources of rigGL (no `#version`, `RIG_IN` prelude).
#     `tools/rigshaderc.py` rewrites each program to Vulkan (one std140 uniform block, numbered
#     bindings and locations), compiles it, and writes `<id>.vert.spv`, `<id>.frag.spv` and a
#     `<id>.vk.json` layout manifest. Done for every app that links a pack registered with
#     PORTABLE (rigVulkan), over all linked packs.
#
# Without glslangValidator the bake is skipped and the `.spv` committed next to the `.glsl`
# in the pack's data/ is deployed as before.
#
# Manual form for a shader outside a pack's data/ tree:
#
#   rigkit_compile_spirv(myApp
#       SHADERS /abs/a.vert.glsl /abs/a.frag.glsl
#       OUT_SUBDIR shaders/mine)            # flat: everything into <exe>/data/shaders/mine
#   rigkit_compile_spirv(myApp SHADERS ... ROOT /abs/pack/data)   # keeps the path under ROOT
include_guard(GLOBAL)

# True (in <out_var>) when @p file is Vulkan GLSL: its first code line is `#version 4xx`.
function(rigkit_spirv_is_vulkan_glsl file out_var)
	set(${out_var} FALSE PARENT_SCOPE)
	file(STRINGS "${file}" _lines LIMIT_COUNT 32)
	foreach(_line IN LISTS _lines)
		string(STRIP "${_line}" _line)
		if(_line STREQUAL "" OR _line MATCHES "^//")
			continue()
		endif()
		if(_line MATCHES "^#version[ \t]+4[0-9][0-9]([ \t]+core)?$")
			set(${out_var} TRUE PARENT_SCOPE)
		endif()
		return()
	endforeach()
endfunction()

# rigkit_register_spirv(<pack_target> SHADER_DIR <abs dir> [DATA_ROOT <abs dir>] [PORTABLE])
#
# Mark the Vulkan GLSL under SHADER_DIR for the app-side bake. PORTABLE says this pack is a
# SPIR-V consumer (rigVulkan): every app that links it also gets the portable shaders of all
# its linked packs baked for Vulkan by tools/rigshaderc.py. DATA_ROOT is the pack's data/
# folder (default: the parent of the `shaders` directory that contains SHADER_DIR). Call from
# the pack's CMakeLists after the target exists. Does nothing when no file qualifies.
function(rigkit_register_spirv pack_target)
	cmake_parse_arguments(RS "PORTABLE" "SHADER_DIR;DATA_ROOT" "" ${ARGN})
	if(NOT TARGET ${pack_target} OR NOT RS_SHADER_DIR)
		message(WARNING "[RigKitSpirv] rigkit_register_spirv needs a target and SHADER_DIR")
		return()
	endif()
	if(RS_PORTABLE)
		set_property(TARGET ${pack_target} PROPERTY RIGKIT_SPIRV_PORTABLE TRUE)
	endif()
	if(NOT RS_DATA_ROOT)
		set(_probe "${RS_SHADER_DIR}")
		while(NOT _probe STREQUAL "" AND NOT _probe MATCHES "/data$")
			get_filename_component(_next "${_probe}" DIRECTORY)
			if(_next STREQUAL _probe)
				break()
			endif()
			set(_probe "${_next}")
		endwhile()
		set(RS_DATA_ROOT "${_probe}")
	endif()

	file(GLOB_RECURSE _all CONFIGURE_DEPENDS
		"${RS_SHADER_DIR}/*.vert.glsl" "${RS_SHADER_DIR}/*.frag.glsl")
	set(_vulkan "")
	foreach(_f IN LISTS _all)
		rigkit_spirv_is_vulkan_glsl("${_f}" _is_vk)
		if(_is_vk)
			list(APPEND _vulkan "${_f}")
		endif()
	endforeach()
	if(NOT _vulkan)
		return()
	endif()
	set_property(TARGET ${pack_target} APPEND PROPERTY RIGKIT_SPIRV_SHADERS ${_vulkan})
	set_property(TARGET ${pack_target} PROPERTY RIGKIT_SPIRV_DATA_ROOT "${RS_DATA_ROOT}")
endfunction()

# rigkit_compile_spirv(<app_target> SHADERS <files...> [OUT_SUBDIR <dir>] [ROOT <abs dir>])
function(rigkit_compile_spirv app_target)
	cmake_parse_arguments(SP "" "OUT_SUBDIR;ROOT" "SHADERS" ${ARGN})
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
		message(STATUS "[RigKitSpirv] glslangValidator not found - skipping SPIR-V bake for ${app_target} (committed .spv are deployed as-is)")
		return()
	endif()

	# One stamp folder and one custom target per call, so several packs can bake into one app.
	get_property(_call_no TARGET ${app_target} PROPERTY RIGKIT_SPIRV_CALLS)
	if(NOT _call_no)
		set(_call_no 0)
	endif()
	math(EXPR _call_no "${_call_no} + 1")
	set_property(TARGET ${app_target} PROPERTY RIGKIT_SPIRV_CALLS ${_call_no})
	set(_spv_stamp_dir "${CMAKE_BINARY_DIR}/spirv/${app_target}/${_call_no}")
	file(MAKE_DIRECTORY "${_spv_stamp_dir}")

	set(_spv_outputs "")
	set(_deploy_commands "")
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

		# Deployed folder under <exe>/data: the path under ROOT, or the flat OUT_SUBDIR.
		set(_deploy_subdir "${SP_OUT_SUBDIR}")
		if(SP_ROOT)
			get_filename_component(_dir "${_abs}" DIRECTORY)
			file(RELATIVE_PATH _deploy_subdir "${SP_ROOT}" "${_dir}")
		endif()
		# Same file name in two folders needs two stamp files.
		string(MAKE_C_IDENTIFIER "${_deploy_subdir}" _slot)
		set(_spv_out "${_spv_stamp_dir}/${_slot}/${_spv_name}")
		file(MAKE_DIRECTORY "${_spv_stamp_dir}/${_slot}")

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
		list(APPEND _deploy_commands
			COMMAND ${CMAKE_COMMAND} -E make_directory
				"$<TARGET_FILE_DIR:${app_target}>/data/${_deploy_subdir}"
			COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_spv_out}"
				"$<TARGET_FILE_DIR:${app_target}>/data/${_deploy_subdir}/")
	endforeach()

	if(NOT _spv_outputs)
		return()
	endif()

	set(_fetch_target "${app_target}_spirv${_call_no}")
	add_custom_target(${_fetch_target} DEPENDS ${_spv_outputs})
	add_dependencies(${app_target} ${_fetch_target})

	add_custom_command(TARGET ${app_target} POST_BUILD
		${_deploy_commands}
		COMMENT "[RigKitSpirv] deploy .spv next to ${app_target}"
		VERBATIM
	)
endfunction()

# rigkit_bake_pack_spirv(<app_target> <pack targets...>)
#
# Bake what each pack registered with rigkit_register_spirv. Called by add_rigkit_application
# after the pack data/ folders are deployed, so a fresh bake replaces the committed `.spv`.
function(rigkit_bake_pack_spirv app_target)
	set(_wants_portable FALSE)
	foreach(_pack IN LISTS ARGN)
		if(NOT TARGET ${_pack})
			continue()
		endif()
		get_target_property(_shaders ${_pack} RIGKIT_SPIRV_SHADERS)
		get_target_property(_root ${_pack} RIGKIT_SPIRV_DATA_ROOT)
		if(_shaders AND _root)
			rigkit_compile_spirv(${app_target} SHADERS ${_shaders} ROOT "${_root}")
		endif()
		get_target_property(_portable ${_pack} RIGKIT_SPIRV_PORTABLE)
		if(_portable)
			set(_wants_portable TRUE)
		endif()
	endforeach()
	if(_wants_portable)
		rigkit_bake_portable_spirv(${app_target} ${ARGN})
	endif()
endfunction()

# rigkit_bake_portable_spirv(<app_target> <pack targets...>)
#
# Run tools/rigshaderc.py over the data/shaders of each pack and deploy the result under
# <exe>/data. One build step per pack; it reruns when any of that pack's .glsl changes.
function(rigkit_bake_portable_spirv app_target)
	find_package(Python3 QUIET COMPONENTS Interpreter)
	find_program(_glslang NAMES glslangValidator
		HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin" "C:/VulkanSDK/*/Bin")
	if(NOT Python3_Interpreter_FOUND OR NOT _glslang)
		message(STATUS "[RigKitSpirv] Python 3 or glslangValidator missing - portable shaders not baked for ${app_target}")
		return()
	endif()
	if(NOT DEFINED RIGKIT_ROOT)
		return()
	endif()

	set(_tool "${RIGKIT_ROOT}/tools/rigshaderc.py")
	set(_include_args "")
	foreach(_pack IN LISTS ARGN)
		if(EXISTS "${RIGKIT_ROOT}/packs/${_pack}/data/shaders")
			list(APPEND _include_args --include-root "${RIGKIT_ROOT}/packs/${_pack}/data/shaders")
		endif()
	endforeach()

	set(_stamps "")
	set(_deploy "")
	foreach(_pack IN LISTS ARGN)
		set(_data "${RIGKIT_ROOT}/packs/${_pack}/data")
		if(NOT EXISTS "${_data}/shaders")
			continue()
		endif()
		file(GLOB_RECURSE _glsl CONFIGURE_DEPENDS "${_data}/shaders/*.glsl")
		if(NOT _glsl)
			continue()
		endif()
		set(_out "${CMAKE_BINARY_DIR}/spirv/${app_target}/portable/${_pack}")
		set(_stamp "${_out}/bake.stamp")
		add_custom_command(
			OUTPUT "${_stamp}"
			COMMAND ${CMAKE_COMMAND} -E make_directory "${_out}/data"
			COMMAND "${Python3_EXECUTABLE}" "${_tool}" bake
				--data-root "${_data}" ${_include_args}
				--glslang "${_glslang}"
				--out "${_out}/data" --stamp "${_stamp}"
			DEPENDS ${_glsl} "${_tool}"
			COMMENT "[RigKitSpirv] ${_pack}: portable GLSL -> Vulkan SPIR-V"
			VERBATIM
		)
		list(APPEND _stamps "${_stamp}")
		list(APPEND _deploy
			COMMAND ${CMAKE_COMMAND} -E copy_directory "${_out}/data"
				"$<TARGET_FILE_DIR:${app_target}>/data")
	endforeach()
	if(NOT _stamps)
		return()
	endif()

	add_custom_target(${app_target}_spirv_portable DEPENDS ${_stamps})
	add_dependencies(${app_target} ${app_target}_spirv_portable)
	add_custom_command(TARGET ${app_target} POST_BUILD
		${_deploy}
		COMMENT "[RigKitSpirv] deploy portable .spv and .vk.json next to ${app_target}"
		VERBATIM
	)
endfunction()
