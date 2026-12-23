# Install the DLLs the installed apps and modules load. Run by the install, after every app is in
# place.
#
# The DLLs are resolved from the installed executables rather than from the build's. In the
# build, vcpkg copies each DLL beside every app that loads it, and those copies are the same file
# in many places. Beside the installed apps there is no DLL yet, so each resolves to vcpkg's own.
#
# @param V3D_DLL_DIRECTORY vcpkg's directory of DLLs for the build's configuration
# @param CMAKE_INSTALL_PREFIX the install root, which holds the apps

# paths are matched with forward slashes, which the exclusions below accept as well as backslashes
if(POLICY CMP0207)
	cmake_policy(SET CMP0207 NEW)
endif()

set(root "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")
file(GLOB apps "${root}/*.exe")
if(NOT apps)
	message(FATAL_ERROR "no app is installed in ${CMAKE_INSTALL_PREFIX} to find the DLLs of")
endif()

# A module Plug loads from a directory of its own, such as hdMoya, loads its DLLs from beside the
# apps, since Windows looks for them beside the executable.
file(GLOB modules "${root}/*/*.dll")

# moya loads its own libraries beside the apps while running, and no app imports them. moya_osl
# loads OSL's and OpenImageIO's DLLs, and moya_hip loads HIP RT's. OIDN's core loads its devices the
# same way.
file(GLOB moya "${root}/moya_*.dll" "${root}/OpenImageDenoise_device_*.dll")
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
file(INSTALL ${resolved} ${usd} DESTINATION "${CMAKE_INSTALL_PREFIX}")
