# hdMoya built for Blender, from the delegate's own sources, against the OpenUSD Blender ships:
# one library, usd_ms, in a namespace of Blender's. The sources name OpenUSD's namespace through
# its macros alone, so they build against either OpenUSD. V3D_BLENDER_LIBRARIES is a checkout of
# Blender's prebuilt libraries for Windows at the tag of the release the module is built for. The
# build reads only usd/, tbb/ and python/ from it.
#
# moya_blender is the add-on, a Python package named moya in blender/addons/ under this directory:
# __init__.py, and hdMoya/ with the module, its plugInfo.json and the files moya loads at run time.
# A zip of it, moya_blender.zip, is what Blender's add-on preferences install from. Blender also
# loads it in place when BLENDER_USER_SCRIPTS names blender/, as the suite's case runs it.
#
# Blender's process has already loaded a library of the same name as some of those moya loads:
# tbb12, MaterialXCore, MaterialXFormat, openvdb, OpenImageIO, OpenImageIO_Util and OIDN's.
# Windows gives a library that asks for a name already loaded the library loaded, wherever it
# lies, unless a manifest redirects the name. The module carries a manifest that names an assembly
# of its own, hdMoya.shared, a directory beside it holding every library the module loads but
# tbb12 and Blender's OpenUSD. Each of those loads from the assembly, the one the module was built
# against, whatever Blender loaded. tbb12 is not in it. OpenUSD's headers compile TBB's code into
# the module, which shares Blender's TBB with usd_ms. The module compiles against Blender's TBB,
# whose tbb12 exports every function the tree's libraries import from theirs.
if(NOT WIN32)
	message(FATAL_ERROR "V3D_BLENDER_LIBRARIES names Blender's libraries for Windows, which build only on Windows.")
endif()
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
	message(FATAL_ERROR "The module for Blender links the release build of Blender's OpenUSD, so it is not built in a Debug build.")
endif()

set(blender "${V3D_BLENDER_LIBRARIES}")
file(GLOB blender_python "${blender}/python/*/include/Python.h")
list(GET blender_python 0 blender_python)
get_filename_component(blender_python "${blender_python}" DIRECTORY)
get_filename_component(blender_python "${blender_python}" DIRECTORY)
get_filename_component(blender_python_version "${blender_python}" NAME)
foreach(file IN ITEMS "${blender}/usd/include/pxr/pxr.h" "${blender}/usd/lib/usd_ms.lib" "${blender}/tbb/include/oneapi/tbb/version.h"
		"${blender}/tbb/lib/tbb12.lib" "${blender_python}/include/Python.h" "${blender_python}/libs/python${blender_python_version}.lib")
	if(NOT EXISTS "${file}")
		message(FATAL_ERROR "V3D_BLENDER_LIBRARIES has no ${file}. It names a checkout of Blender's lib-windows_x64 with usd/, tbb/ "
			"and python/'s include/ and libs/ in it.")
	endif()
endforeach()

# Blender's OpenUSD, with the TBB and the Python its headers include. OpenUSD's headers name
# Python's when OpenUSD is built with Python, as Blender's is, and Python's header names its import
# library for the linker.
add_library(v3d_blender_usd SHARED IMPORTED)
set_target_properties(v3d_blender_usd PROPERTIES
	IMPORTED_IMPLIB "${blender}/usd/lib/usd_ms.lib"
	IMPORTED_LOCATION "${blender}/usd/lib/usd_ms.dll"
	INTERFACE_COMPILE_DEFINITIONS "PXR_BOOST_PYTHON_NO_PY_SIGNATURES"
	INTERFACE_LINK_LIBRARIES "${blender}/tbb/lib/tbb12.lib"
	INTERFACE_LINK_DIRECTORIES "${blender_python}/libs")

set(module_directory "${CMAKE_CURRENT_BINARY_DIR}/blender-module")
get_target_property(sources hdMoya SOURCES)
add_library(hdMoya_blender MODULE ${sources} "${CMAKE_CURRENT_SOURCE_DIR}/blender/hdMoya.manifest")
set_target_properties(hdMoya_blender PROPERTIES OUTPUT_NAME "hdMoya" PREFIX "" LIBRARY_OUTPUT_DIRECTORY "${module_directory}")
# Blender's headers come before every other include directory, so that the tree's OpenUSD and TBB,
# in vcpkg's include directory, are never read in their place.
target_include_directories(hdMoya_blender SYSTEM BEFORE PRIVATE "${blender}/usd/include" "${blender}/tbb/include" "${blender_python}/include")
target_include_directories(hdMoya_blender PRIVATE ${V3D_ROOT})
target_compile_options(hdMoya_blender PRIVATE /EHsc /utf-8 "/FI${CMAKE_CURRENT_SOURCE_DIR}/blender/Windows.h")
target_compile_definitions(hdMoya_blender PRIVATE ${V3D_MOYA_HYDRA_DEFINITIONS})
# Blender's OpenUSD in place of the tree's, which hdMoya links as hd, cameraUtil, hdsi, pxOsd and
# sdf: usd_ms holds every one.
target_link_libraries(hdMoya_blender PRIVATE v3dlib_moya v3dlib_moya_kernel v3dlib_log v3dlib_type v3d_blender_usd glm::glm Boost::filesystem)
# OIDN's libraries beside the module, from where the assembly takes them. OIDN's core loads its CPU
# device from beside itself, which is then the assembly's.
v3d_moya_denoiser_libraries(hdMoya_blender)

# The add-on: its package, the module, its plugInfo.json, and the run-time files moya finds beside
# the module, which its plugInfo.json says.
set(addon "${CMAKE_CURRENT_BINARY_DIR}/blender/addons/moya")
file(GENERATE OUTPUT "${module_directory}/plugInfo.json" INPUT "${CMAKE_CURRENT_SOURCE_DIR}/blender/plugInfo.json.in")
set(stamp "${CMAKE_CURRENT_BINARY_DIR}/moya_blender.stamp")
get_property(isas GLOBAL PROPERTY V3D_MOYA_CPU_ISAS)
set(copies "")
foreach(isa IN LISTS isas)
	list(APPEND copies "$<TARGET_FILE:moya_cpu_${isa}>")
endforeach()
add_custom_command(OUTPUT "${stamp}"
	COMMAND ${CMAKE_COMMAND} -E rm -rf "${addon}"
	COMMAND ${CMAKE_COMMAND} -E make_directory "${addon}/hdMoya"
	COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_CURRENT_SOURCE_DIR}/blender/__init__.py" "${addon}"
	COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:hdMoya_blender>" "${module_directory}/plugInfo.json" ${copies} "${addon}/hdMoya"
	COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_BINARY_DIR}/materialx" "${addon}/hdMoya/materialx"
	COMMAND ${CMAKE_COMMAND} "-DMODULE=${module_directory}" "-DDESTINATION=${addon}/hdMoya/hdMoya.shared" "-DMT=${CMAKE_MT}"
		"-DMANIFEST=${CMAKE_CURRENT_SOURCE_DIR}/blender/hdMoya.manifest" -P "${CMAKE_CURRENT_SOURCE_DIR}/blender/Assembly.cmake"
	COMMAND ${CMAKE_COMMAND} -E chdir "${CMAKE_CURRENT_BINARY_DIR}/blender/addons" ${CMAKE_COMMAND} -E tar cf "${CMAKE_CURRENT_BINARY_DIR}/moya_blender.zip" --format=zip moya
	COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
	DEPENDS hdMoya_blender "$<TARGET_FILE:hdMoya_blender>" ${copies} "${CMAKE_CURRENT_SOURCE_DIR}/blender/__init__.py"
		"${CMAKE_CURRENT_SOURCE_DIR}/blender/plugInfo.json.in" "${CMAKE_CURRENT_SOURCE_DIR}/blender/Assembly.cmake"
		"${CMAKE_CURRENT_SOURCE_DIR}/blender/hdMoya.manifest"
	COMMENT "Making moya's add-on for Blender"
	VERBATIM)
add_custom_target(moya_blender ALL DEPENDS "${stamp}")
# the directory BLENDER_USER_SCRIPTS names for Blender to load the add-on in place
set_target_properties(moya_blender PROPERTIES V3D_SCRIPTS "${CMAKE_CURRENT_BINARY_DIR}/blender")
add_dependencies(moya_blender hdMoya_blender)
foreach(isa IN LISTS isas)
	add_dependencies(moya_blender "moya_cpu_${isa}")
endforeach()
