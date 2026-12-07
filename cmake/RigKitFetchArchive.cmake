# Script mode, run by rigkit_deploy_runtime (RigKitRuntime.cmake). Not included by apps.
#
#   -DRT_MODE=download -DRT_NAME=<id> -DRT_URL=<url> -DRT_SHA256=<hex> -DRT_OUT=<file>
#   -DRT_MODE=extract  -DRT_NAME=<id> -DRT_ARCHIVE=<file> -DRT_DEST=<dir> [-DRT_EXECUTABLES=a;b]
#
# download: fetch once, verify SHA256, refuse to keep a file that does not match.
# extract:  unpack, flatten a single wrapper folder, mark executables on UNIX.
if(NOT RT_MODE OR NOT RT_NAME)
	message(FATAL_ERROR "RigKitFetchArchive.cmake needs RT_MODE and RT_NAME")
endif()

if(RT_MODE STREQUAL "download")
	if(NOT RT_URL OR NOT RT_OUT OR NOT RT_SHA256)
		message(FATAL_ERROR "[${RT_NAME}] download needs RT_URL, RT_OUT, RT_SHA256")
	endif()
	get_filename_component(_dir "${RT_OUT}" DIRECTORY)
	file(MAKE_DIRECTORY "${_dir}")
	string(TOLOWER "${RT_SHA256}" _want)

	if(EXISTS "${RT_OUT}")
		file(SHA256 "${RT_OUT}" _have)
		string(TOLOWER "${_have}" _have)
		if(_have STREQUAL _want)
			return()
		endif()
		file(REMOVE "${RT_OUT}")
	endif()

	message(STATUS "[${RT_NAME}] downloading ${RT_URL}")
	file(DOWNLOAD "${RT_URL}" "${RT_OUT}" SHOW_PROGRESS STATUS _st TLS_VERIFY ON)
	list(GET _st 0 _code)
	if(NOT _code EQUAL 0)
		list(GET _st 1 _msg)
		file(REMOVE "${RT_OUT}")
		message(FATAL_ERROR "[${RT_NAME}] download failed: ${_msg}")
	endif()
	file(SHA256 "${RT_OUT}" _have)
	string(TOLOWER "${_have}" _have)
	if(NOT _have STREQUAL _want)
		file(REMOVE "${RT_OUT}")
		message(FATAL_ERROR "[${RT_NAME}] SHA256 mismatch\n  got  ${_have}\n  want ${_want}")
	endif()
	return()
endif()

if(RT_MODE STREQUAL "extract")
	if(NOT RT_ARCHIVE OR NOT RT_DEST)
		message(FATAL_ERROR "[${RT_NAME}] extract needs RT_ARCHIVE and RT_DEST")
	endif()
	if(NOT EXISTS "${RT_ARCHIVE}")
		message(FATAL_ERROR "[${RT_NAME}] missing archive: ${RT_ARCHIVE}")
	endif()
	file(REMOVE_RECURSE "${RT_DEST}")
	file(MAKE_DIRECTORY "${RT_DEST}")

	# MSYS cmake -E tar fails restoring times on .zip; PowerShell is the Windows path.
	set(_use_powershell FALSE)
	if(RT_ARCHIVE MATCHES "\\.[Zz][Ii][Pp]$")
		if(WIN32 OR CMAKE_HOST_WIN32 OR "$ENV{OS}" STREQUAL "Windows_NT")
			set(_use_powershell TRUE)
		endif()
	endif()

	if(_use_powershell)
		set(_ps "")
		if(EXISTS "$ENV{SystemRoot}/System32/WindowsPowerShell/v1.0/powershell.exe")
			set(_ps "$ENV{SystemRoot}/System32/WindowsPowerShell/v1.0/powershell.exe")
		else()
			find_program(_ps NAMES pwsh powershell)
		endif()
		if(_ps STREQUAL "")
			message(FATAL_ERROR "[${RT_NAME}] PowerShell not found; cannot extract ${RT_ARCHIVE}")
		endif()
		execute_process(
			COMMAND "${_ps}" -NoProfile -Command
				"Expand-Archive -LiteralPath '${RT_ARCHIVE}' -DestinationPath '${RT_DEST}' -Force"
			RESULT_VARIABLE _rc ERROR_VARIABLE _err)
		if(NOT _rc EQUAL 0)
			message(FATAL_ERROR "[${RT_NAME}] Expand-Archive failed (${_rc}): ${_err}")
		endif()
	else()
		execute_process(
			COMMAND ${CMAKE_COMMAND} -E chdir "${RT_DEST}"
				${CMAKE_COMMAND} -E tar xf "${RT_ARCHIVE}"
			RESULT_VARIABLE _rc ERROR_VARIABLE _err)
		if(NOT _rc EQUAL 0)
			message(FATAL_ERROR "[${RT_NAME}] extract failed (${_rc}): ${_err}")
		endif()
	endif()

	# Release archives often wrap everything in one folder. Hoist it so the runtime
	# executables always sit directly in RT_DEST.
	file(GLOB _kids LIST_DIRECTORIES true "${RT_DEST}/*")
	list(LENGTH _kids _count)
	if(_count EQUAL 1 AND IS_DIRECTORY "${_kids}")
		file(GLOB _inner LIST_DIRECTORIES true "${_kids}/*")
		foreach(_item IN LISTS _inner)
			get_filename_component(_leaf "${_item}" NAME)
			file(RENAME "${_item}" "${RT_DEST}/${_leaf}")
		endforeach()
		file(REMOVE_RECURSE "${_kids}")
	endif()

	if(UNIX AND RT_EXECUTABLES)
		foreach(_exe IN LISTS RT_EXECUTABLES)
			if(EXISTS "${RT_DEST}/${_exe}")
				file(CHMOD "${RT_DEST}/${_exe}" PERMISSIONS
					OWNER_READ OWNER_WRITE OWNER_EXECUTE
					GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
			endif()
		endforeach()
	endif()
	return()
endif()

message(FATAL_ERROR "[${RT_NAME}] unknown RT_MODE '${RT_MODE}'")
