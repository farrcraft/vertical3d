# Install the DLLs the installed apps and modules load. Run by the install, after every app is in
# place.
#
# A DLL is looked for beside the file that loads it first, and then in vcpkg's directory. In the
# build, vcpkg copies each DLL beside every app that loads it. An install root may hold the DLLs of
# an earlier install. The scan therefore reads the apps and modules from a directory that holds
# only what this install put in place, so every other DLL resolves to vcpkg's own.
#
# @param V3D_DLL_DIRECTORY vcpkg's directory of DLLs for the build's configuration
# @param V3D_SCAN_DIRECTORY a directory of the build's, which is emptied and then removed
# @param CMAKE_INSTALL_PREFIX the install root, which holds the apps
# @param CMAKE_INSTALL_MANIFEST_FILES every file this install has put in place, which CMake keeps

# paths are matched with forward slashes, which the exclusions below accept as well as backslashes
if(POLICY CMP0207)
	cmake_policy(SET CMP0207 NEW)
endif()

set(root "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")
file(REMOVE_RECURSE "${V3D_SCAN_DIRECTORY}")
foreach(file IN LISTS CMAKE_INSTALL_MANIFEST_FILES)
	if(file MATCHES "\\.(exe|dll)$")
		cmake_path(RELATIVE_PATH file BASE_DIRECTORY "${CMAKE_INSTALL_PREFIX}" OUTPUT_VARIABLE name)
		cmake_path(GET name PARENT_PATH directory)
		file(MAKE_DIRECTORY "${V3D_SCAN_DIRECTORY}/${directory}")
		# a link where the two are on one volume, and a copy elsewhere
		file(CREATE_LINK "${root}/${name}" "${V3D_SCAN_DIRECTORY}/${name}" COPY_ON_ERROR)
	endif()
endforeach()

file(GLOB apps "${V3D_SCAN_DIRECTORY}/*.exe")
if(NOT apps)
	message(FATAL_ERROR "no app is installed in ${CMAKE_INSTALL_PREFIX} to find the DLLs of")
endif()

# A module Plug loads from a directory of its own, such as hdMoya, loads its DLLs from beside the
# apps, since Windows looks for them beside the executable.
file(GLOB modules "${V3D_SCAN_DIRECTORY}/*/*.dll")

# moya loads its own libraries beside the apps while running, and no app imports them. moya_osl
# loads OSL's and OpenImageIO's DLLs, and moya_hip loads HIP RT's. OIDN's core loads its devices the
# same way.
file(GLOB moya "${V3D_SCAN_DIRECTORY}/moya_*.dll" "${V3D_SCAN_DIRECTORY}/OpenImageDenoise_device_*.dll")
list(APPEND modules ${moya})

# OpenUSD's plugInfo.json files name every library of OpenUSD's, and Plug loads one when a plugin
# it holds is asked for, as usdImaging loads each of its scene index plugins. With OpenUSD's
# plugins installed, so is every library of OpenUSD's, with the DLLs those load.
set(usd "")
if(EXISTS "${root}/usd/plugInfo.json")
	file(GLOB usd "${V3D_DLL_DIRECTORY}/usd_*.dll")
endif()

# The system's DLLs are left out, and so are the Vulkan loader and AMD's HIP runtime, which come
# with the GPU driver. OIDN's HIP device imports the runtime.
file(GET_RUNTIME_DEPENDENCIES
	EXECUTABLES ${apps}
	LIBRARIES ${usd}
	MODULES ${modules}
	DIRECTORIES "${V3D_DLL_DIRECTORY}"
	PRE_EXCLUDE_REGEXES "^api-ms-" "^ext-ms-" "^vulkan-1\\.dll$" "^amdhip64_[0-9]+\\.dll$"
	POST_EXCLUDE_REGEXES "[/\\\\][Ss]ystem32[/\\\\]"
	RESOLVED_DEPENDENCIES_VAR resolved
	UNRESOLVED_DEPENDENCIES_VAR unresolved)
if(unresolved)
	message(FATAL_ERROR "the installed apps load DLLs that are not in ${V3D_DLL_DIRECTORY}: ${unresolved}")
endif()

# A DLL found in the scan's directory, such as HIP RT's, is one an install rule put in place
set(dlls ${usd})
foreach(file IN LISTS resolved)
	cmake_path(IS_PREFIX V3D_SCAN_DIRECTORY "${file}" NORMALIZE placed)
	if(NOT placed)
		list(APPEND dlls "${file}")
	endif()
endforeach()
file(INSTALL ${dlls} DESTINATION "${CMAKE_INSTALL_PREFIX}")
file(REMOVE_RECURSE "${V3D_SCAN_DIRECTORY}")
