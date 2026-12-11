# What the CUDA library shares with libmoya beyond the GPU layer. That is its table's version, the
# builds it adds and the callables its pipelines link. It is also what an OptiX launch gives its
# program, what a program reads of it, and the traversal kernel code takes. Headers alone, built
# whether or not the back end is, since libmoya's CUDA device is.
add_library("v3dlib_moya_cuda" INTERFACE "Asking.h" "CallablesInput.h" "Chain.h" "Counted.h" "Gpu.h" "Launch.h" "Module.h" "Placing.h" "Program.h" "Structures.h" "StructuresInput.h"
	"Tracing.h" "Traversal.h")
target_include_directories("v3dlib_moya_cuda" INTERFACE "${V3D_ROOT}")

# INTERFACE: a program reads its region as the GPU layer's, the traversal holds the kernel's
# primitives and gives its hits, and a build fails with the type library's failure.
target_link_libraries("v3dlib_moya_cuda" INTERFACE v3dlib_moya_gpu v3dlib_moya_kernel v3dlib_type)

if(NOT V3D_MOYA_CUDA)
	return()
endif()

# The CUDA back end. nvcc compiles its programs ahead of time, each source to one module of
# OptiX-IR, as the output of a custom command. The host's compiler is nvcc's host compiler, and
# builds every target of the tree.

set(V3D_CUDA_PATH "$ENV{CUDA_PATH}" CACHE PATH "The CUDA toolkit whose nvcc compiles moya's OptiX programs")

# nvcc is looked for again whenever the toolkit's path changes, since find_program keeps what it
# found in the cache.
if(NOT "${V3D_CUDA_PATH}" STREQUAL "${V3D_CUDA_NVCC_UNDER}")
	unset(V3D_CUDA_NVCC CACHE)
endif()
find_program(V3D_CUDA_NVCC NAMES nvcc PATHS "${V3D_CUDA_PATH}/bin" NO_DEFAULT_PATH)
set(V3D_CUDA_NVCC_UNDER "${V3D_CUDA_PATH}" CACHE INTERNAL "The toolkit V3D_CUDA_NVCC was found under")
if(NOT V3D_CUDA_NVCC)
	message(FATAL_ERROR "V3D_MOYA_CUDA needs the CUDA toolkit's nvcc, which is not under V3D_CUDA_PATH (${V3D_CUDA_PATH})")
endif()

# OptiX's headers, from the optix port, which the manifest's cuda feature installs.
find_package(optix CONFIG)
if(NOT optix_FOUND)
	message(FATAL_ERROR "V3D_MOYA_CUDA needs OptiX's headers, from the optix port, which vcpkg installs with the manifest's cuda feature")
endif()

# OIDN's CUDA device, which oidn[cuda] builds: a module OIDN's core loads from beside itself, which
# denoises pictures in the GPU's memory. It reaches CUDA through the driver, as the CUDA library
# does.
include("${OpenImageDenoise_DIR}/OpenImageDenoiseCuda.cmake" OPTIONAL RESULT_VARIABLE oidn_cuda)
if(NOT oidn_cuda)
	message(FATAL_ERROR "V3D_MOYA_CUDA needs OIDN built with its CUDA device, oidn[cuda], which the OIDN at ${OpenImageDenoise_DIR} is not")
endif()
set(V3D_MOYA_OIDN_CUDA "$<IF:$<CONFIG:Debug>,${OpenImageDenoise_CUDA_MODULE_DEBUG},${OpenImageDenoise_CUDA_MODULE_RELEASE}>" CACHE INTERNAL
	"OIDN's CUDA device, which OIDN's core loads from beside itself")

# A program's rules on the device are the kernel target's on the CPU: its standard, no exceptions,
# no RTTI and no fused multiply and add. MSVC's standard headers name typeid unless static RTTI is
# off, and throw unless exceptions are. Device code is always optimised, since a debug build of it
# is too slow to render with.
#
# The programs are compiled for compute_75, the oldest architecture CUDA 13 and OptiX take, and the
# driver compiles them for the GPU present. Relocatable device code lets a header define a table for
# the device inline. nvcc reports a call from kernel code to a host function as a warning and then
# drops the calling function's body, so those warnings, 20011 and 20014, are errors. A call to a
# standard function that is constexpr, such as std::min, is allowed on the device.
#
# nvcc preprocesses with its host compiler, so MSVC is given the same rules: no RTTI, which its
# standard headers refuse with static RTTI off. MSVC reports C++98 in __cplusplus unless it is told
# to report the standard, and glm then takes it for a compiler without constexpr.
set(V3D_MOYA_CUDA_FLAGS -x cu -optix-ir -rdc=true -arch=compute_75 -std=c++20 -O3 -fmad=false --expt-relaxed-constexpr
	--diag-error=20011,20014 -D_HAS_STATIC_RTTI=0 -D_HAS_EXCEPTIONS=0 "-ccbin=${CMAKE_CXX_COMPILER}" "-I${V3D_ROOT}"
	"-isystem=${optix_INCLUDE_DIR}")
if(MSVC)
	list(APPEND V3D_MOYA_CUDA_FLAGS -Xcompiler=/GR-,/Zc:__cplusplus)
endif()
if(V3D_MOYA_RGB)
	list(APPEND V3D_MOYA_CUDA_FLAGS -DMOYA_RGB)
endif()
if(V3D_WARNINGS_AS_ERRORS)
	list(APPEND V3D_MOYA_CUDA_FLAGS -Werror=all-warnings)
endif()
set(V3D_MOYA_CUDA_FLAGS "${V3D_MOYA_CUDA_FLAGS}" CACHE INTERNAL "What nvcc compiles moya's OptiX programs with")

# nvcc accepts only some versions of some host compilers, and fails on every source with one it
# does not. The configure stops here instead, with nvcc's reason.
set(probe "${CMAKE_CURRENT_BINARY_DIR}/Probe.cxx")
file(WRITE "${probe}" "#include <cmath>\n#include <optix.h>\n")
execute_process(COMMAND "${V3D_CUDA_NVCC}" ${V3D_MOYA_CUDA_FLAGS} -o "${CMAKE_CURRENT_BINARY_DIR}/Probe.optixir" "${probe}"
	RESULT_VARIABLE probed OUTPUT_VARIABLE said ERROR_VARIABLE said)
if(NOT probed EQUAL 0)
	message(FATAL_ERROR "nvcc at ${V3D_CUDA_NVCC} cannot compile OptiX's programs with ${CMAKE_CXX_COMPILER} as its host compiler. "
		"A CUDA toolkit that accepts this compiler is needed.\n${said}")
endif()

# Compiles a source of OptiX programs into one module of OptiX-IR, named <name>.optixir in the
# current binary directory. A function a program reaches that is not marked MOYA_KERNEL fails the
# compile.
#
# glm and NanoVDB are system headers, read from their targets when the build is generated, since
# glm's target is an alias.
#
# @param name the module's name
# @param source the source, compiled as CUDA
# @param variable the variable set to the module's path
function(v3d_moya_cuda_programs name source variable)
	set(includes "$<REMOVE_DUPLICATES:$<TARGET_PROPERTY:glm::glm,INTERFACE_INCLUDE_DIRECTORIES>;$<TARGET_PROPERTY:OpenVDB::nanovdb,INTERFACE_INCLUDE_DIRECTORIES>>")
	set(includes "-isystem=$<JOIN:${includes},;-isystem=>")
	set(output "${CMAKE_CURRENT_BINARY_DIR}/${name}.optixir")
	add_custom_command(OUTPUT "${output}"
		COMMAND "${V3D_CUDA_NVCC}" ${V3D_MOYA_CUDA_FLAGS} "${includes}" -MD -MF "${output}.d" -MT "${output}" -o "${output}" "${source}"
		DEPENDS "${source}"
		DEPFILE "${output}.d"
		COMMENT "Compiling ${name}'s OptiX programs"
		COMMAND_EXPAND_LISTS
		VERBATIM)
	set(${variable} "${output}" PARENT_SCOPE)
endfunction()

# Compiles a source of OptiX callables into one module of PTX, named <name>.ptx in the current
# binary directory, as v3d_moya_cuda_programs compiles a module of OptiX-IR. A function the source
# declares and does not define is left for a pipeline to find in another module.
#
# @param name the module's name
# @param source the source, compiled as CUDA
# @param variable the variable set to the module's path
function(v3d_moya_cuda_ptx name source variable)
	set(includes "$<REMOVE_DUPLICATES:$<TARGET_PROPERTY:glm::glm,INTERFACE_INCLUDE_DIRECTORIES>;$<TARGET_PROPERTY:OpenVDB::nanovdb,INTERFACE_INCLUDE_DIRECTORIES>>")
	set(includes "-isystem=$<JOIN:${includes},;-isystem=>")
	set(flags ${V3D_MOYA_CUDA_FLAGS})
	list(TRANSFORM flags REPLACE "^-optix-ir$" "-ptx")
	set(output "${CMAKE_CURRENT_BINARY_DIR}/${name}.ptx")
	add_custom_command(OUTPUT "${output}"
		COMMAND "${V3D_CUDA_NVCC}" ${flags} "${includes}" -MD -MF "${output}.d" -MT "${output}" -o "${output}" "${source}"
		DEPENDS "${source}"
		DEPFILE "${output}.d"
		COMMENT "Compiling ${name}'s OptiX callables"
		COMMAND_EXPAND_LISTS
		VERBATIM)
	set(${variable} "${output}" PARENT_SCOPE)
endfunction()

# The CUDA device's programs: every program the device launches, in one module.
v3d_moya_cuda_programs(moya_cuda "${CMAKE_CURRENT_SOURCE_DIR}/Kernels.cxx" programs)
add_custom_target(moya_cuda_programs ALL DEPENDS ${programs})
set(V3D_MOYA_CUDA_PROGRAMS "${programs}" CACHE INTERNAL "The CUDA device's module of OptiX-IR")

# The CUDA library, which libmoya loads at run time from the running executable's directory. It is
# built by the host's compiler, reads CUDA's and OptiX's headers alone, and loads CUDA's driver and
# OptiX by name, so it links nothing of either. It loads the device's module of programs from
# beside itself. Its symbols are hidden but for the table it exports.
get_filename_component(module "${programs}" NAME)
add_library(moya_cuda SHARED
	"Library.cxx"
	"internal/Callables.h" "internal/Callables.cxx"
	"internal/Current.h" "internal/Current.cxx"
	"internal/Driver.h" "internal/Driver.cxx"
	"internal/DriverGpu.h" "internal/DriverGpu.cxx"
	"internal/DriverStructures.h" "internal/DriverStructures.cxx"
	"internal/Programs.h" "internal/Programs.cxx")
set_target_properties(moya_cuda PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
target_compile_definitions(moya_cuda PRIVATE V3D_MOYA_CUDA_MODULE="${module}")
target_include_directories(moya_cuda SYSTEM PRIVATE "${V3D_CUDA_PATH}/include")
target_link_libraries(moya_cuda PRIVATE v3dlib_moya_gpu v3dlib_moya_cuda v3dlib_moya_kernel v3dlib_type Boost::filesystem optix::headers ${CMAKE_DL_LIBS})
add_dependencies(moya_cuda moya_cuda_programs)
# A shared library links the tree's static libraries in, which on Linux have to be compiled
# position independent. vcpkg's packages already are.
set_target_properties(v3dlib_type v3dlib_moya_kernel PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Builds the CUDA library and the device's module before an executable that loads them, and copies
# them beside it, with OIDN's CUDA device, which OIDN's core loads from beside itself. The copy is
# a target of its own that runs on every build, so a library or module that changed is copied even
# when the executable is not linked again.
#
# @param target the executable
function(v3d_moya_cuda_libraries target)
	add_custom_target("${target}_cuda_libraries"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:moya_cuda>" "${V3D_MOYA_CUDA_PROGRAMS}" "${V3D_MOYA_OIDN_CUDA}"
			"$<TARGET_FILE_DIR:${target}>"
		VERBATIM)
	add_dependencies("${target}_cuda_libraries" moya_cuda moya_cuda_programs)
	add_dependencies(${target} "${target}_cuda_libraries")
endfunction()
