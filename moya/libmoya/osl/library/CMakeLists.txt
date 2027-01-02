# What moya_osl shares with libmoya: the table of entry points it exports and the types it passes.
# Headers alone, built whether or not OSL is, since libmoya's loader reads the table.
add_library("v3dlib_moya_osl" INTERFACE "Description.h" "Hit.h" "Making.h" "Module.h" "Parameter.h" "Point.h" "Services.h" "Shader.h" "Shape.h"
		"Texture.h")
target_include_directories("v3dlib_moya_osl" INTERFACE "${V3D_ROOT}")
target_link_libraries("v3dlib_moya_osl" INTERFACE v3dlib_moya_kernel)

if(NOT V3D_MOYA_OSL)
	return()
endif()

# OSL, from the manifest's osl feature, or from the prefix a build without vcpkg installs it in, as
# the Flatpak does. Its package finds OpenImageIO, which OSL's shading system needs a texture
# system of.
find_package(OSL CONFIG REQUIRED)
find_package(TBB CONFIG REQUIRED)

# The prefix OSL is installed in, which holds its headers. vcpkg and OSL's own install put its
# package in different directories below the prefix, so the prefix is found from the headers.
get_filename_component(V3D_OSL_PREFIX "${OSL_INCLUDE_DIR}/.." ABSOLUTE)

# The library that holds OSL's shading system. libmoya loads it from moya's run-time directory, as
# it loads the CPU's libraries, and reaches it through the table it exports alone. It links OSL and
# OpenImageIO, and never libmoya.
add_library("moya_osl" SHARED "Entry.cxx" "internal/Closures.h" "internal/Closures.cxx" "internal/ClosureParameters.h" "internal/Flattener.h" "internal/Globals.h" "internal/Errors.h" "internal/Errors.cxx" "internal/Group.h" "internal/Lookups.h" "internal/Renderer.h" "internal/Renderer.cxx"
	"internal/Shading.h" "internal/Shading.cxx" "internal/Shaders.h" "internal/Shaders.cxx")
set_target_properties("moya_osl" PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
# PRIVATE: the library exports the table, and its shading system is OSL's, made with one of
# OpenImageIO's texture systems. It compiles a shader's source with OSL's compiler and reads a
# compiled shader's parameters with OSL's query. Each thread's shading context is held through
# TBB. A group's closures are flattened as the kernel's bsdf/Nodes.h lays them out.
target_link_libraries("moya_osl" PRIVATE v3dlib_moya_osl v3dlib_moya_kernel OSL::oslexec OSL::oslcomp OSL::oslquery OpenImageIO::OpenImageIO TBB::tbb)
# A host such as moya may hold OpenImageIO and OpenEXR too, so the library keeps its own to itself
# and exports the function that gives its table, which Module.h names.
v3d_private_symbols("moya_osl" moya_osl_module)
if(MSVC)
	target_compile_options("moya_osl" PRIVATE /EHsc /utf-8)
endif()

# moya's services to OSL on the CUDA device, from cuda/Services.cxx, which moya_osl holds as LLVM
# bitcode and as PTX. A build without the CUDA back end holds none.
#
# LLVM's Clang compiles the services as CUDA for the device alone, with OSL's headers and the
# kernel's. It follows the kernel's rules: no fused multiply and add, and MOYA_RGB when the kernel
# has it. The services then read the kernel's structures as the device's programs lay them out.
# They are compiled as OSL compiles a group, so that a group can inline them: for sm_60 and PTX
# 6.0, with denormals flushed to zero. LLVM refuses to link code that flushes them with code that
# keeps them. They hold no variable, not even a switch's jump table, since OSL declares every
# variable of the bitcode it links as one another module defines. Every function but those OSL
# calls is then made internal, so that no module's copy of a kernel function meets another's when
# OptiX links them. CUDA 13 has no textureReference, which Clang's texture intrinsics name, and the
# services read no texture through them.
set(services "${CMAKE_CURRENT_BINARY_DIR}/MoyaOslServices.cxx")
if(V3D_MOYA_CUDA)
	set(V3D_LLVM_TOOLS "${V3D_OSL_PREFIX}/tools/llvm")
	foreach(tool clang++ opt llc)
		string(MAKE_C_IDENTIFIER "${tool}" variable)
		find_program(V3D_LLVM_${variable} NAMES "${tool}" PATHS "${V3D_LLVM_TOOLS}" NO_DEFAULT_PATH)
		if(NOT V3D_LLVM_${variable})
			message(FATAL_ERROR "V3D_MOYA_OSL with V3D_MOYA_CUDA needs LLVM's ${tool} in ${V3D_LLVM_TOOLS}, which the llvm port installs with OSL")
		endif()
	endforeach()
	set(flags --language=cuda --cuda-device-only --cuda-gpu-arch=sm_60 "--cuda-path=${V3D_CUDA_PATH}" -std=c++20 -O3 -fno-math-errno -ffp-contract=off -fcuda-flush-denormals-to-zero -fno-jump-tables
		-Wno-unknown-cuda-version -Wno-ignored-attributes -Wno-unknown-attributes -D__CLANG_CUDA_TEXTURE_INTRINSICS_H__ -D_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH
		-DNDEBUG -DOIIO_NO_SSE "-I${V3D_ROOT}" "-isystem${V3D_OSL_PREFIX}/include")
	if(V3D_MOYA_RGB)
		list(APPEND flags -DMOYA_RGB)
	endif()
	if(V3D_WARNINGS_AS_ERRORS)
		list(APPEND flags -Wall -Werror)
	endif()
	set(source "${CMAKE_CURRENT_SOURCE_DIR}/cuda/Services.cxx")
	set(compiled "${CMAKE_CURRENT_BINARY_DIR}/MoyaOslServices.bc")
	set(internal "${CMAKE_CURRENT_BINARY_DIR}/MoyaOslServicesInternal.bc")
	set(ptx "${CMAKE_CURRENT_BINARY_DIR}/MoyaOslServices.ptx")
	add_custom_command(OUTPUT "${compiled}"
		COMMAND "${V3D_LLVM_clang__}" ${flags} -c -emit-llvm -MD -MF "${compiled}.d" -MT "${compiled}" -o "${compiled}" "${source}"
		DEPENDS "${source}"
		DEPFILE "${compiled}.d"
		COMMENT "Compiling moya's services to OSL for CUDA"
		VERBATIM)
	add_custom_command(OUTPUT "${internal}" "${ptx}"
		COMMAND "${V3D_LLVM_opt}" "-passes=internalize,globaldce" "-internalize-public-api-list=osl_*,rs_*,rend_*,__direct_callable__*" -o "${internal}" "${compiled}"
		COMMAND "${V3D_LLVM_llc}" -march=nvptx64 -mcpu=sm_60 -mattr=+ptx60 -o "${ptx}" "${internal}"
		DEPENDS "${compiled}"
		VERBATIM)
	add_custom_command(OUTPUT "${services}"
		COMMAND ${CMAKE_COMMAND} "-DBITCODE=${internal}" "-DPTX=${ptx}" "-DOUT=${services}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cuda/Embed.cmake"
		DEPENDS "${internal}" "${ptx}" "${CMAKE_CURRENT_SOURCE_DIR}/cuda/Embed.cmake"
		VERBATIM)
else()
	execute_process(COMMAND ${CMAKE_COMMAND} "-DOUT=${services}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cuda/Embed.cmake")
endif()
set_source_files_properties("${services}" PROPERTIES SKIP_LINTING ON)
target_sources("moya_osl" PRIVATE "cuda/Embedded.h" "${services}")

# What OSL installs beside its libraries: oslc and oslinfo, which its package names as executables,
# and the standard headers a shader includes, such as stdosl.h, in share/OSL/shaders below the
# prefix. The tools run in Release, which vcpkg builds alone and names for every configuration, so
# a package's Release tool is taken when it gives one.
foreach(tool oslc oslinfo)
	get_target_property(location "OSL::${tool}" IMPORTED_LOCATION_RELEASE)
	if(NOT location)
		get_target_property(location "OSL::${tool}" LOCATION)
	endif()
	if(NOT location OR NOT EXISTS "${location}")
		message(FATAL_ERROR "V3D_MOYA_OSL needs OSL's ${tool}, and OSL's package at ${OSL_DIR} names none that exists")
	endif()
	string(TOUPPER "${tool}" upper)
	set(V3D_OSL_${upper} "${location}" CACHE INTERNAL "OSL's ${tool}")
endforeach()
set(V3D_OSL_HEADERS "${V3D_OSL_PREFIX}/share/OSL/shaders" CACHE INTERNAL "OSL's standard headers for shaders, such as stdosl.h")
if(NOT EXISTS "${V3D_OSL_HEADERS}/stdosl.h")
	message(FATAL_ERROR "V3D_MOYA_OSL needs stdosl.h in ${V3D_OSL_HEADERS}, where OSL installs its standard headers")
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
		COMMAND "${V3D_OSL_OSLC}" -q "-I${V3D_OSL_HEADERS}" -o "${oso}" "${source}"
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
	install(PROGRAMS "${V3D_OSL_OSLC}" "${V3D_OSL_OSLINFO}" DESTINATION "${V3D_INSTALL_APP_DIR}" CONFIGURATIONS Release)
	v3d_install_beside_moya(DIRECTORY "osl" "${V3D_OSL_HEADERS}" FILES_MATCHING PATTERN "*.h")
endfunction()
