# hdMoya, moya's Hydra render delegate: a module that Plug loads through the plugInfo.json beside
# it, which names the module and its renderer plugin's type. prim/ reads each prim type the walk
# takes from the scene index. The same sources build the module for Blender, in Blender.cmake.
add_library(hdMoya MODULE
	"Fields.h" "Fields.cxx"
	"Materials.h" "Materials.cxx"
	"Observer.h" "Observer.cxx"
	"Products.h" "Products.cxx"
	"RenderBuffer.h" "RenderBuffer.cxx"
	"RenderDelegate.h" "RenderDelegate.cxx"
	"RenderPass.h" "RenderPass.cxx"
	"Renderer.h" "Renderer.cxx"
	"RendererPlugin.h" "RendererPlugin.cxx"
	"Setter.h" "Setter.cxx"
	"SubsetSprim.h" "SubsetSprim.cxx"
	"Subsets.h" "Subsets.cxx"
	"Walk.h" "Walk.cxx"
	"prim/Camera.h" "prim/Camera.cxx"
	"prim/Curves.h" "prim/Curves.cxx"
	"prim/Instancer.h" "prim/Instancer.cxx"
	"prim/Light.h" "prim/Light.cxx"
	"prim/Material.h" "prim/Material.cxx"
	"prim/Mesh.h" "prim/Mesh.cxx"
	"prim/Motion.h" "prim/Motion.cxx"
	"prim/Placing.h" "prim/Placing.cxx"
	"prim/Points.h" "prim/Points.cxx"
	"prim/Primvar.h" "prim/Primvar.cxx"
	"prim/Quadric.h" "prim/Quadric.cxx"
	"prim/Settings.h" "prim/Settings.cxx"
	"prim/Shape.h" "prim/Shape.cxx"
	"prim/Volume.h" "prim/Volume.cxx"
	"prim/Value.h"
	"prim/figure/Pose.h" "prim/figure/Pose.cxx")

# Plug finds a module by its name alone, so the module has no prefix on any platform.
set_target_properties(hdMoya PROPERTIES PREFIX "")

# The delegate's sources include headers by their path from the repository root, as a suite's do.
target_include_directories(hdMoya PRIVATE ${V3D_ROOT})
if(MSVC)
	target_compile_options(hdMoya PRIVATE /EHsc /utf-8)
endif()

# Hydra's data sources hold a std::shared_ptr through the std::atomic_load and atomic_store
# overloads, which C++20 deprecates. MSVC reports the deprecation in its own <memory>, which is
# not an external header, so it is silenced for every source that includes Hydra's headers.
set(V3D_MOYA_HYDRA_DEFINITIONS _SILENCE_CXX20_OLD_SHARED_PTR_ATOMIC_SUPPORT_DEPRECATION_WARNING)
# moya.exe, in the directory above, is a Hydra host too.
set(V3D_MOYA_HYDRA_DEFINITIONS ${V3D_MOYA_HYDRA_DEFINITIONS} PARENT_SCOPE)
target_compile_definitions(hdMoya PRIVATE ${V3D_MOYA_HYDRA_DEFINITIONS})

# OpenUSD's headers include libstdc++'s deprecated <ext/hash_set> under GCC, whose #warning stops
# a build that treats warnings as errors. The warning is OpenUSD's, so it is off for every source
# that includes Hydra's headers.
set(V3D_MOYA_HYDRA_OPTIONS "$<$<CXX_COMPILER_ID:GNU>:-Wno-deprecated>")
set(V3D_MOYA_HYDRA_OPTIONS ${V3D_MOYA_HYDRA_OPTIONS} PARENT_SCOPE)
target_compile_options(hdMoya PRIVATE ${V3D_MOYA_HYDRA_OPTIONS})

# PUBLIC: the delegate's headers name libmoya's scene and session, api/colour, the log, api/type's
# Failure and glm's vectors. They derive from Hydra's renderer plugin, render delegate, render pass
# and render buffer, in hd. Nothing links the module, so PUBLIC says only what its headers name.
# PRIVATE: the render pass reads a pass's framing, and the walk conforms a camera's aperture to it,
# through cameraUtil. The walk reads an asset's path from a setting or a material, and a material
# parameter's role, through sdf, and gives a material's file in its generic form through
# Boost.Filesystem. It reads a mesh's subdivision scheme and tags by pxOsd's tokens. The delegate
# observes the terminal scene index through hdsi's render settings filtering, light linking,
# implicit surface and velocity motion scene indices. The renderer plugin reads its plugInfo.json
# through plug and js.
target_link_libraries(hdMoya PUBLIC v3dlib_moya v3dlib_colour v3dlib_log v3dlib_type hd glm::glm)
target_link_libraries(hdMoya PRIVATE v3dlib_moya_kernel cameraUtil hdsi js plug pxOsd sdf Boost::filesystem)
# The module links libmoya and the tree's other static libraries in, which Linux needs compiled
# position independent.
if(NOT WIN32)
	v3d_position_independent(hdMoya)
endif()

# A host such as moya holds libmoya and its libraries too, so the module keeps its own to itself.
v3d_private_symbols(hdMoya)

# The module denoises through OIDN, whose libraries are copied beside it with the others it loads,
# and from there beside each host.
v3d_moya_denoiser_libraries(hdMoya)

# The plugInfo.json beside the module, naming it by its file's name on this platform.
file(GENERATE OUTPUT "$<TARGET_FILE_DIR:hdMoya>/plugInfo.json" INPUT "${CMAKE_CURRENT_SOURCE_DIR}/plugInfo.json.in")

# Copies hdMoya and its plugInfo.json into hdMoya/ beside an executable that loads it through
# Plug, which the executable registers the directory with. The shared libraries the module loads,
# and OpenUSD's, are copied beside the executable: Plug opens a module by its path, and Windows
# looks for the libraries it loads beside the executable, not beside the module. The copy is a
# rule whose input is the module, so that a module built again is copied again.
#
# @param target the executable that loads the delegate
function(v3d_moya_hydra_plugin target)
	set(copier "${target}_hdMoya")
	set(stamp "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/${copier}.stamp")
	set(libraries "")
	if(WIN32)
		set(libraries COMMAND ${CMAKE_COMMAND} "-DMODULE=$<TARGET_FILE_DIR:hdMoya>" "-DUSD=$<TARGET_FILE_DIR:usd>"
			"-DDESTINATION=$<TARGET_FILE_DIR:${target}>"
			-P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Libraries.cmake")
	endif()
	add_custom_command(OUTPUT "${stamp}"
		COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target}>/hdMoya"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:hdMoya>" "$<TARGET_FILE_DIR:hdMoya>/plugInfo.json"
			"$<TARGET_FILE_DIR:${target}>/hdMoya"
		${libraries}
		COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
		DEPENDS "$<TARGET_FILE:hdMoya>" "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/plugInfo.json.in" "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/Libraries.cmake"
		COMMENT "Copying hdMoya beside ${target}"
		COMMAND_EXPAND_LISTS
		VERBATIM)
	add_custom_target(${copier} DEPENDS "${stamp}")
	add_dependencies(${copier} hdMoya)
	add_dependencies(${target} ${copier})
endfunction()

if(V3D_BLENDER_LIBRARIES)
	include("${CMAKE_CURRENT_SOURCE_DIR}/Blender.cmake")
endif()

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
