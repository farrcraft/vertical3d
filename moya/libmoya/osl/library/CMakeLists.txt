# What moya_osl shares with libmoya: the table of entry points it exports and the types it passes.
# Headers alone, built whether or not OSL is, since libmoya's loader reads the table.
add_library("v3dlib_moya_osl" INTERFACE "Description.h" "Hit.h" "Making.h" "Module.h" "Parameter.h" "Point.h" "Services.h" "Shader.h" "Shape.h"
		"Texture.h")
target_include_directories("v3dlib_moya_osl" INTERFACE "${V3D_ROOT}")

if(NOT V3D_MOYA_OSL)
	return()
endif()

# OSL, from the manifest's osl feature. Its package finds OpenImageIO, which OSL's shading system
# needs a texture system of.
find_package(OSL CONFIG REQUIRED)
find_package(TBB CONFIG REQUIRED)

# The library that holds OSL's shading system. libmoya loads it from moya's run-time directory, as
# it loads the CPU's libraries, and reaches it through the table it exports alone. It links OSL and
# OpenImageIO, and never libmoya.
add_library("moya_osl" SHARED "Entry.cxx" "internal/Closures.h" "internal/Closures.cxx" "internal/Errors.h" "internal/Errors.cxx" "internal/Group.h" "internal/Renderer.h" "internal/Renderer.cxx"
	"internal/Shading.h" "internal/Shading.cxx" "internal/Shaders.h" "internal/Shaders.cxx")
set_target_properties("moya_osl" PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
# PRIVATE: the library exports the table, and its shading system is OSL's, made with one of
# OpenImageIO's texture systems. It compiles a shader's source with OSL's compiler and reads a
# compiled shader's parameters with OSL's query. Each thread's shading context is held through
# TBB. A group's closures are flattened as the kernel's bsdf/Nodes.h lays them out.
target_link_libraries("moya_osl" PRIVATE v3dlib_moya_osl v3dlib_moya_kernel OSL::oslexec OSL::oslcomp OSL::oslquery OpenImageIO::OpenImageIO TBB::tbb)
if(MSVC)
	target_compile_options("moya_osl" PRIVATE /EHsc /utf-8)
endif()

# What OSL installs beside its package: oslc and oslinfo, which vcpkg keeps among its tools, and the
# standard headers a shader includes, such as stdosl.h. The tools are built in Release alone.
get_filename_component(V3D_OSL_PREFIX "${OSL_DIR}/../.." ABSOLUTE)
set(V3D_OSL_TOOLS "${V3D_OSL_PREFIX}/tools/openshadinglanguage" CACHE INTERNAL "OSL's oslc and oslinfo, with the libraries they load")
set(V3D_OSL_HEADERS "${OSL_DIR}/shaders" CACHE INTERNAL "OSL's standard headers for shaders, such as stdosl.h")
if(NOT EXISTS "${V3D_OSL_TOOLS}/oslc${CMAKE_EXECUTABLE_SUFFIX}" OR NOT EXISTS "${V3D_OSL_HEADERS}/stdosl.h")
	message(FATAL_ERROR "V3D_MOYA_OSL needs oslc in ${V3D_OSL_TOOLS} and stdosl.h in ${V3D_OSL_HEADERS}, which the openshadinglanguage port installs")
endif()

# Builds moya_osl before an executable that loads it, and copies it beside the executable with the
# libraries it loads: OSL's, OpenImageIO's and theirs, which vcpkg copies beside moya_osl. OSL's
# standard headers are copied into osl/ beside them, where moya_osl's compiler finds stdosl.h, as
# an install places them. The copy is a target of its own that runs on every build, so a library
# that changed is copied even when the executable is not linked again.
#
# @param target the executable
function(v3d_moya_osl_library target)
	add_custom_target("${target}_osl_library"
		COMMAND ${CMAKE_COMMAND} "-DFROM=$<TARGET_FILE_DIR:moya_osl>" "-DTO=$<TARGET_FILE_DIR:${target}>" -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/CopyLibraries.cmake"
		COMMAND ${CMAKE_COMMAND} -E copy_directory "${V3D_OSL_HEADERS}" "$<TARGET_FILE_DIR:${target}>/osl"
		VERBATIM)
	add_dependencies("${target}_osl_library" moya_osl)
	add_dependencies(${target} "${target}_osl_library")
endfunction()

# Compiles an OSL shader with oslc, against OSL's standard headers, into an .oso in the build tree.
#
# @param name the custom target that compiles it
# @param source the .osl file
# @param out the variable given the path of the .oso
function(v3d_moya_osl_compile name source out)
	get_filename_component(stem "${source}" NAME_WE)
	set(oso "${CMAKE_CURRENT_BINARY_DIR}/osl/${stem}.oso")
	add_custom_command(OUTPUT "${oso}"
		COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/osl"
		COMMAND "${V3D_OSL_TOOLS}/oslc${CMAKE_EXECUTABLE_SUFFIX}" -q "-I${V3D_OSL_HEADERS}" -o "${oso}" "${source}"
		MAIN_DEPENDENCY "${source}"
		COMMENT "oslc ${stem}"
		VERBATIM)
	add_custom_target("${name}" DEPENDS "${oso}")
	set(${out} "${oso}" PARENT_SCOPE)
endfunction()

# Installs moya_osl, oslc and oslinfo beside the apps, and OSL's standard headers in osl/ beside
# them. The install's search for DLLs finds the libraries each of them loads. oslc and oslinfo are
# Release builds, so a Debug install leaves them out.
function(v3d_install_moya_osl)
	install(TARGETS "moya_osl" RUNTIME DESTINATION "${V3D_INSTALL_APP_DIR}" LIBRARY DESTINATION "${V3D_INSTALL_APP_DIR}")
	install(PROGRAMS "${V3D_OSL_TOOLS}/oslc${CMAKE_EXECUTABLE_SUFFIX}" "${V3D_OSL_TOOLS}/oslinfo${CMAKE_EXECUTABLE_SUFFIX}"
		DESTINATION "${V3D_INSTALL_APP_DIR}" CONFIGURATIONS Release)
	install(DIRECTORY "${V3D_OSL_HEADERS}/" DESTINATION "${V3D_INSTALL_APP_DIR}/osl" FILES_MATCHING PATTERN "*.h")
endfunction()
