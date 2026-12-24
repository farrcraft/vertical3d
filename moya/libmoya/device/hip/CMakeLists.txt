# What the HIP library shares with libmoya beyond the GPU layer: its GPU, which builds HIP RT's
# hierarchies, its table's version, and HIP RT's traversal. Headers alone, built whether or not the
# back end is, since libmoya's HIP device is.
add_library("v3dlib_moya_hip" INTERFACE "Asking.h" "Chain.h" "Counted.h" "Gpu.h" "Hierarchies.h" "HierarchiesInput.h" "Module.h" "Slot.h" "Tracing.h" "Traversal.h")
target_include_directories("v3dlib_moya_hip" INTERFACE "${V3D_ROOT}")

# INTERFACE: the GPU's calls return a Failure, and the traversal holds kernel types.
target_link_libraries("v3dlib_moya_hip" INTERFACE v3dlib_moya_gpu v3dlib_moya_kernel v3dlib_type)

if(NOT V3D_MOYA_HIP)
	return()
endif()

# The HIP back end. ROCm's clang compiles its kernels ahead of time, into one code object for each
# GPU target, each the output of a custom command. MSVC builds the library that runs them, as it
# builds the rest of the tree.

set(V3D_HIP_PATH "$ENV{HIP_PATH}" CACHE PATH "The ROCm whose clang compiles moya's HIP kernels")
# A generic target covers every GPU of its generation, but only HIP 7 loads one, and HIP RT
# compiles no hardware ray tracing for one. Windows drivers may hold HIP 6 alone, so each GPU of
# RDNA 2, 3 and 4 is named there. The list is of the GPUs HIP RT traces on in hardware, in the order
# of their generations.
#
# Elsewhere HIP is 7, and RDNA 2 and 3 have a generic target each. HIP RT's host library lays out an
# RDNA 4 GPU's hierarchies for its hardware, and only kernels that name the GPU read that layout, so
# each RDNA 4 GPU is named there too.
if(WIN32)
	set(targets gfx1030 gfx1031 gfx1032 gfx1033 gfx1034 gfx1035 gfx1036
		gfx1100 gfx1101 gfx1102 gfx1103 gfx1150 gfx1151 gfx1152 gfx1153
		gfx1200 gfx1201)
else()
	set(targets gfx10-3-generic gfx11-generic gfx1200 gfx1201)
endif()
set(V3D_MOYA_HIP_TARGETS "${targets}" CACHE STRING "The GPU targets moya's HIP kernels are compiled for")

# A wheel of ROCm keeps its clang and device libraries under lib/llvm, and the HIP SDK's installer
# keeps them at its root.
find_program(V3D_HIP_CLANG NAMES clang++ PATHS "${V3D_HIP_PATH}/lib/llvm/bin" "${V3D_HIP_PATH}/bin" NO_DEFAULT_PATH)
find_path(V3D_HIP_DEVICE_LIBRARIES NAMES ockl.bc PATHS "${V3D_HIP_PATH}/lib/llvm/amdgcn/bitcode" "${V3D_HIP_PATH}/amdgcn/bitcode" NO_DEFAULT_PATH)
if(NOT V3D_HIP_CLANG OR NOT V3D_HIP_DEVICE_LIBRARIES)
	message(FATAL_ERROR "V3D_MOYA_HIP needs ROCm's clang and device libraries, which are not under V3D_HIP_PATH (${V3D_HIP_PATH})")
endif()

# ROCm's HIP runtime, which the HIP library of a build tree tries first.
find_file(V3D_HIP_RUNTIME NAMES amdhip64_7.dll libamdhip64.so PATHS "${V3D_HIP_PATH}/bin" "${V3D_HIP_PATH}/lib" NO_DEFAULT_PATH)

# A kernel's rules on the device are the kernel target's on the CPU: its standard, no exceptions,
# no RTTI and no fused multiply and add. MSVC's standard headers name typeid unless static RTTI is
# off, and throw unless exceptions are. Device code is always optimised, since a debug build of it
# is too slow to render with.
set(V3D_MOYA_HIP_FLAGS -x hip --cuda-device-only -std=c++20 -O3 -ffp-contract=off -fno-exceptions -fno-rtti
	-D_HAS_STATIC_RTTI=0 -D_HAS_EXCEPTIONS=0 -Wall -Wextra "--rocm-path=${V3D_HIP_PATH}" "--rocm-device-lib-path=${V3D_HIP_DEVICE_LIBRARIES}"
	"-I${V3D_ROOT}")
if(V3D_MOYA_RGB)
	list(APPEND V3D_MOYA_HIP_FLAGS -DMOYA_RGB)
endif()
if(V3D_WARNINGS_AS_ERRORS)
	list(APPEND V3D_MOYA_HIP_FLAGS -Werror)
endif()
set(V3D_MOYA_HIP_FLAGS "${V3D_MOYA_HIP_FLAGS}" CACHE INTERNAL "What ROCm's clang compiles moya's HIP kernels with")

# A clang that MSVC's standard library does not accept fails on every HIP source, since HIP's own
# headers include <cmath>. The configure stops here instead, with the reason.
set(probe "${CMAKE_CURRENT_BINARY_DIR}/Probe.cxx")
file(WRITE "${probe}" "#include <cmath>\n")
list(GET V3D_MOYA_HIP_TARGETS 0 first)
execute_process(COMMAND "${V3D_HIP_CLANG}" ${V3D_MOYA_HIP_FLAGS} "--offload-arch=${first}" -fsyntax-only "${probe}"
	RESULT_VARIABLE probed OUTPUT_VARIABLE said ERROR_VARIABLE said)
if(NOT probed EQUAL 0)
	message(FATAL_ERROR "ROCm's clang at ${V3D_HIP_CLANG} cannot compile HIP against this compiler's standard library. "
		"A ROCm whose clang is as new as the standard library asks is needed.\n${said}")
endif()

# HIP RT, from its port: the host library the HIP library links, and the sources of its device
# code. ROCm's clang compiles that code here, as it compiles moya's kernels, since HIP RT's bitcode
# links only with code from the same compiler.
find_package(hiprt CONFIG REQUIRED)
# each install of the port writes its configuration again, so a compile of HIP RT's sources depends
# on it rather than on headers the compiler is told are the system's
set(V3D_MOYA_HIPRT_INSTALLED "${hiprt_CONFIG}" CACHE INTERNAL "The configuration of the HIP RT the HIP back end compiles against")
# an executable in another directory copies the library beside itself
set_target_properties(hiprt::hiprt PROPERTIES IMPORTED_GLOBAL TRUE)

# HIP RT's own code is compiled with fast math, as its project compiles it. Its builders' kernels
# and Orochi's sort are each one code object for every target. HIP RT's library loads them from
# beside itself, by the names hiprt.h gives.
set(V3D_MOYA_HIPRT_FLAGS -x hip --cuda-device-only -std=c++17 -O3 -ffast-math -fno-exceptions -fno-rtti -D_HAS_STATIC_RTTI=0
	-D_HAS_EXCEPTIONS=0 -DHIPRT_BITCODE_LINKING "--rocm-path=${V3D_HIP_PATH}" "--rocm-device-lib-path=${V3D_HIP_DEVICE_LIBRARIES}"
	"-I${hiprt_DEVICE_SOURCES}" "-I${hiprt_DEVICE_SOURCES}/contrib/Orochi")
if(WIN32)
	list(APPEND V3D_MOYA_HIPRT_FLAGS -DHIPCC_OS_WINDOWS)
else()
	list(APPEND V3D_MOYA_HIPRT_FLAGS -DHIPCC_OS_LINUX)
endif()
set(V3D_MOYA_HIPRT_FLAGS "${V3D_MOYA_HIPRT_FLAGS}" CACHE INTERNAL "What ROCm's clang compiles HIP RT's device code with")

file(STRINGS "${hiprt_DEVICE_SOURCES}/hiprt/hiprt.h" versions REGEX "^#define (HIPRT|HIP)_VERSION_STR ")
set(hiprt_version "")
set(hip_version "")
foreach(line IN LISTS versions)
	if(line MATCHES "^#define HIPRT_VERSION_STR \"([^\"]*)\"")
		set(hiprt_version "${CMAKE_MATCH_1}")
	elseif(line MATCHES "^#define HIP_VERSION_STR \"([^\"]*)\"")
		set(hip_version "${CMAKE_MATCH_1}")
	endif()
endforeach()
if(hiprt_version STREQUAL "" OR hip_version STREQUAL "")
	message(FATAL_ERROR "HIP RT's header at ${hiprt_DEVICE_SOURCES}/hiprt/hiprt.h does not name its kernels' files")
endif()
find_program(V3D_HIP_BUNDLER NAMES clang-offload-bundler PATHS "${V3D_HIP_PATH}/lib/llvm/bin" "${V3D_HIP_PATH}/bin" NO_DEFAULT_PATH)
if(NOT V3D_HIP_BUNDLER)
	message(FATAL_ERROR "V3D_MOYA_HIP needs ROCm's clang-offload-bundler, which is not under V3D_HIP_PATH (${V3D_HIP_PATH})")
endif()

# Compiles a source of HIP RT's for each target, and bundles the results into one file as clang
# does. clang compiles one command's targets in turn, which takes many minutes for the builders, so
# each target is a command of its own.
#
# @param output the bundle
# @param source the source
# @param ARGN the flags beside V3D_MOYA_HIPRT_FLAGS
function(v3d_moya_hiprt_bundle output source)
	get_filename_component(name "${output}" NAME_WE)
	if(WIN32)
		set(empty NUL)
	else()
		set(empty /dev/null)
	endif()
	# the bundle's first entry is the host's, which holds nothing
	set(entries "host-x86_64-unknown-linux-gnu")
	set(inputs "-input=${empty}")
	set(objects "")
	foreach(target IN LISTS V3D_MOYA_HIP_TARGETS)
		set(object "${CMAKE_CURRENT_BINARY_DIR}/${name}_${target}.o")
		add_custom_command(OUTPUT "${object}"
			COMMAND "${V3D_HIP_CLANG}" ${V3D_MOYA_HIPRT_FLAGS} "--offload-arch=${target}" --no-gpu-bundle-output ${ARGN} -o "${object}" "${source}"
			DEPENDS "${V3D_MOYA_HIPRT_INSTALLED}"
			COMMENT "Compiling ${name} for ${target}"
			COMMAND_EXPAND_LISTS
			VERBATIM)
		string(APPEND entries ",hipv4-amdgcn-amd-amdhsa--${target}")
		list(APPEND inputs "-input=${object}")
		list(APPEND objects "${object}")
	endforeach()
	add_custom_command(OUTPUT "${output}"
		COMMAND "${V3D_HIP_BUNDLER}" -type=o -bundle-align=4096 "-targets=${entries}" ${inputs} "-output=${output}"
		DEPENDS ${objects}
		COMMENT "Bundling ${name} for the HIP targets"
		VERBATIM)
endfunction()

set(builders "${CMAKE_CURRENT_BINARY_DIR}/hiprt${hiprt_version}_${hip_version}_amd.hipfb")
v3d_moya_hiprt_bundle("${builders}" "${hiprt_DEVICE_SOURCES}/hiprt/impl/hiprt_kernels.h"
	-mllvm -amdgpu-early-inline-all=false -mllvm -amdgpu-function-calls=true)
set(sorts "${CMAKE_CURRENT_BINARY_DIR}/oro_compiled_kernels.hipfb")
v3d_moya_hiprt_bundle("${sorts}" "${hiprt_DEVICE_SOURCES}/contrib/Orochi/ParallelPrimitives/RadixSortKernels.h" -include hip/hip_runtime.h)
add_custom_target(moya_hiprt_kernels ALL DEPENDS "${builders}" "${sorts}")
set(V3D_MOYA_HIPRT_KERNELS "${builders};${sorts}" CACHE INTERNAL "HIP RT's builders and Orochi's sort, which HIP RT loads from beside itself")

# OIDN's HIP device, which oidn[hip] builds: a module OIDN's core loads from beside itself, which
# denoises pictures in the GPU's memory. It reaches HIP's runtime by the runtime's name, which holds
# HIP's major version, and finds the one the HIP library loaded. vcpkg does not track the ROCm the
# port compiled it with, so the configure stops when the two majors differ.
include("${OpenImageDenoise_DIR}/OpenImageDenoiseHip.cmake" OPTIONAL RESULT_VARIABLE oidn_hip)
if(NOT oidn_hip)
	message(FATAL_ERROR "V3D_MOYA_HIP needs OIDN built with its HIP device, oidn[hip], which the OIDN at ${OpenImageDenoise_DIR} is not")
endif()
file(STRINGS "${V3D_HIP_PATH}/include/hip/hip_version.h" hip_major REGEX "^#define HIP_VERSION_MAJOR ")
if(NOT hip_major MATCHES "^#define HIP_VERSION_MAJOR ([0-9]+)")
	message(FATAL_ERROR "V3D_MOYA_HIP finds no HIP_VERSION_MAJOR in ${V3D_HIP_PATH}/include/hip/hip_version.h")
endif()
if(NOT CMAKE_MATCH_1 EQUAL OpenImageDenoise_HIP_VERSION_MAJOR)
	message(FATAL_ERROR "OIDN's HIP device was compiled against HIP ${OpenImageDenoise_HIP_VERSION_MAJOR}, and the ROCm at ${V3D_HIP_PATH} holds HIP ${CMAKE_MATCH_1}. "
		"vcpkg does not rebuild oidn[hip] when ROCm changes, so remove oidn and install it again.")
endif()
set(V3D_MOYA_OIDN_HIP "$<IF:$<CONFIG:Debug>,${OpenImageDenoise_HIP_MODULE_DEBUG},${OpenImageDenoise_HIP_MODULE_RELEASE}>" CACHE INTERNAL
	"OIDN's HIP device, which OIDN's core loads from beside itself")

# HIP RT's device code for each target, as bitcode a source that traces through it links with.
foreach(target IN LISTS V3D_MOYA_HIP_TARGETS)
	set(library "${CMAKE_CURRENT_BINARY_DIR}/hiprt_${target}.bc")
	add_custom_command(OUTPUT "${library}"
		COMMAND "${V3D_HIP_CLANG}" ${V3D_MOYA_HIPRT_FLAGS} "--offload-arch=${target}" -fgpu-rdc -c --gpu-bundle-output -emit-llvm
			-o "${library}" "${hiprt_DEVICE_SOURCES}/hiprt/impl/hiprt_kernels_bitcode.h"
		DEPENDS "${V3D_MOYA_HIPRT_INSTALLED}"
		COMMENT "Compiling HIP RT's device code for ${target}"
		COMMAND_EXPAND_LISTS
		VERBATIM)
	set("V3D_MOYA_HIPRT_${target}" "${library}" CACHE INTERNAL "HIP RT's device code for ${target}, as bitcode")
endforeach()

# Compiles a source of HIP kernels into one code object for each target in V3D_MOYA_HIP_TARGETS,
# named <name>_<target>.hsaco in the current binary directory. A function a kernel reaches that is
# not marked MOYA_KERNEL fails the compile.
#
# A source that traces through HIP RT names HIPRT. It is compiled to bitcode and linked with HIP
# RT's bitcode for the same target, and defines HIP RT's custom functions. Each side's bitcode
# carries its own rule on contraction, so moya's kernels keep theirs and HIP RT keeps its fast math.
#
# glm and NanoVDB are system headers, read from their targets when the build is generated, since
# glm's target is an alias. A compile for the device alone makes no dependency file from -MD, so
# the device's own compiler is asked for one, which lists the headers outside the system's.
#
# @param name the code objects' name
# @param source the source, compiled as HIP
# @param variable the variable set to the code objects' paths
# @param HIPRT the source traces through HIP RT
function(v3d_moya_hip_kernels name source variable)
	cmake_parse_arguments(PARSE_ARGV 3 arg "HIPRT" "" "")
	set(includes "$<REMOVE_DUPLICATES:$<TARGET_PROPERTY:glm::glm,INTERFACE_INCLUDE_DIRECTORIES>;$<TARGET_PROPERTY:OpenVDB::nanovdb,INTERFACE_INCLUDE_DIRECTORIES>>")
	set(includes "-isystem$<JOIN:${includes},;-isystem>")
	set(outputs "")
	foreach(target IN LISTS V3D_MOYA_HIP_TARGETS)
		set(output "${CMAKE_CURRENT_BINARY_DIR}/${name}_${target}.hsaco")
		if(NOT arg_HIPRT)
			add_custom_command(OUTPUT "${output}"
				COMMAND "${V3D_HIP_CLANG}" ${V3D_MOYA_HIP_FLAGS} "--offload-arch=${target}" "${includes}"
					-Xclang -dependency-file -Xclang "${output}.d" -Xclang -MT -Xclang "${output}" -o "${output}" "${source}"
				DEPENDS "${source}"
				DEPFILE "${output}.d"
				COMMENT "Compiling ${name}'s HIP kernels for ${target}"
				COMMAND_EXPAND_LISTS
				VERBATIM)
			list(APPEND outputs "${output}")
			continue()
		endif()
		set(bitcode "${CMAKE_CURRENT_BINARY_DIR}/${name}_${target}.bc")
		add_custom_command(OUTPUT "${bitcode}"
			COMMAND "${V3D_HIP_CLANG}" ${V3D_MOYA_HIP_FLAGS} "--offload-arch=${target}" "${includes}" "-isystem${hiprt_DEVICE_SOURCES}"
				-DHIPRT_BITCODE_LINKING -fgpu-rdc -c --gpu-bundle-output -emit-llvm
				-Xclang -dependency-file -Xclang "${bitcode}.d" -Xclang -MT -Xclang "${bitcode}" -o "${bitcode}" "${source}"
			DEPENDS "${source}" "${V3D_MOYA_HIPRT_INSTALLED}"
			DEPFILE "${bitcode}.d"
			COMMENT "Compiling ${name}'s HIP kernels for ${target}"
			COMMAND_EXPAND_LISTS
			VERBATIM)
		add_custom_command(OUTPUT "${output}"
			COMMAND "${V3D_HIP_CLANG}" -fgpu-rdc --hip-link --cuda-device-only -O3 "--offload-arch=${target}"
				"--rocm-path=${V3D_HIP_PATH}" "--rocm-device-lib-path=${V3D_HIP_DEVICE_LIBRARIES}" -o "${output}" "${bitcode}"
				"${V3D_MOYA_HIPRT_${target}}"
			DEPENDS "${bitcode}" "${V3D_MOYA_HIPRT_${target}}"
			COMMENT "Linking ${name}'s HIP kernels with HIP RT for ${target}"
			VERBATIM)
		list(APPEND outputs "${output}")
	endforeach()
	set(${variable} "${outputs}" PARENT_SCOPE)
endfunction()

# The HIP device's kernels: every kernel function a device launches.
v3d_moya_hip_kernels(moya_hip "${CMAKE_CURRENT_SOURCE_DIR}/Kernels.cxx" kernels HIPRT)
add_custom_target(moya_hip_kernels ALL DEPENDS ${kernels})
set(V3D_MOYA_HIP_CODE_OBJECTS "${kernels}" CACHE INTERNAL "The HIP device's code objects, one for each GPU target")

# The HIP library, which libmoya loads at run time from the running executable's directory. It is
# built by the host's compiler, reads HIP's headers alone, and loads HIP's runtime by name, so it
# links nothing from HIP. It links HIP RT's library, which loads the runtime it is given. It loads
# the first of the device's code objects beside it that the GPU runs. Its symbols are hidden but for
# the table it exports.
if(NOT V3D_HIP_RUNTIME)
	message(FATAL_ERROR "V3D_MOYA_HIP needs ROCm's HIP runtime, which is not under V3D_HIP_PATH (${V3D_HIP_PATH})")
endif()
set(names "")
foreach(kernel IN LISTS kernels)
	get_filename_component(name "${kernel}" NAME)
	list(APPEND names "${name}")
endforeach()
string(REPLACE ";" "|" names "${names}")
add_library(moya_hip SHARED
	"Library.cxx"
	"internal/Runtime.h" "internal/Runtime.cxx"
	"internal/RuntimeGpu.h" "internal/RuntimeGpu.cxx"
	"internal/RuntimeHierarchies.h" "internal/RuntimeHierarchies.cxx")
set_target_properties(moya_hip PROPERTIES PREFIX "" CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
# an install holds HIP RT's library beside this one, where Windows looks without being told
if(NOT WIN32)
	set_target_properties(moya_hip PROPERTIES INSTALL_RPATH "$ORIGIN")
endif()
target_compile_definitions(moya_hip PRIVATE __HIP_PLATFORM_AMD__ V3D_MOYA_HIP_CODE_OBJECTS="${names}")
target_include_directories(moya_hip SYSTEM PRIVATE "${V3D_HIP_PATH}/include")
# HIP's headers define __noinline__ as nothing, and GCC 16's <format> uses the word as an attribute,
# which is then a syntax error. <format> is therefore read before any header of HIP's.
if(NOT WIN32)
	target_compile_options(moya_hip PRIVATE "SHELL:-include format")
endif()
target_link_libraries(moya_hip PRIVATE v3dlib_moya_gpu v3dlib_moya_hip v3dlib_type Boost::filesystem hiprt::hiprt ${CMAKE_DL_LIBS})
add_dependencies(moya_hip moya_hip_kernels moya_hiprt_kernels)

# The runtimes the library tries, which it reads from beside itself: this build's ROCm, and then
# those a release tries. A build tree alone holds the file. The library holds no path of the
# build's, so the one a release ships loads the driver's runtime.
if(WIN32)
	set(usual "amdhip64_7.dll\namdhip64_6.dll\n")
else()
	set(usual "libamdhip64.so.7\n")
endif()
set(runtimes "${CMAKE_CURRENT_BINARY_DIR}/moya_hip_runtimes.txt")
file(CONFIGURE OUTPUT "${runtimes}" CONTENT "${V3D_HIP_RUNTIME}\n${usual}" @ONLY NEWLINE_STYLE UNIX)
set(V3D_MOYA_HIP_RUNTIMES "${runtimes}" CACHE INTERNAL "The list of HIP runtimes a build tree's HIP library tries")

# A shared library links the tree's static libraries in, which on Linux have to be compiled
# position independent. vcpkg's packages already are.
set_target_properties(v3dlib_type v3dlib_moya_kernel PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Builds the HIP library and the device's code objects before an executable that loads them, and
# copies them beside it. HIP RT's library and the code objects it loads are copied with them, and so
# is OIDN's HIP device, which OIDN's core loads from beside itself. The list of runtimes that
# names this build's ROCm is copied too.
# The copy is a target of its own that runs on every build, so a library or code object that
# changed is copied even when the executable is not linked again.
#
# @param target the executable
function(v3d_moya_hip_libraries target)
	set(copies COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:moya_hip>" "$<TARGET_FILE:hiprt::hiprt>" "${V3D_MOYA_OIDN_HIP}"
		"${V3D_MOYA_HIP_RUNTIMES}" "$<TARGET_FILE_DIR:${target}>")
	foreach(kernel IN LISTS V3D_MOYA_HIP_CODE_OBJECTS V3D_MOYA_HIPRT_KERNELS)
		list(APPEND copies COMMAND ${CMAKE_COMMAND} -E copy_if_different "${kernel}" "$<TARGET_FILE_DIR:${target}>")
	endforeach()
	add_custom_target("${target}_hip_libraries" ${copies} VERBATIM)
	add_dependencies("${target}_hip_libraries" moya_hip moya_hip_kernels moya_hiprt_kernels)
	add_dependencies(${target} "${target}_hip_libraries")
endfunction()

# Installs beside the apps what v3d_moya_hip_libraries copies beside a build's, for moya, the editor
# and hdMoya to load. The list of runtimes is left out, since it names a ROCm of this machine.
# Without it the HIP library tries the runtimes a release uses. OIDN's HIP device goes beside OIDN's
# core, which is beside the apps on Windows alone. Elsewhere the core is the system's or the
# Flatpak's, and its own install holds the device.
function(v3d_install_moya_hip)
	install(TARGETS moya_hip RUNTIME DESTINATION "${V3D_INSTALL_APP_DIR}" LIBRARY DESTINATION "${V3D_INSTALL_APP_DIR}")
	install(FILES "$<TARGET_FILE:hiprt::hiprt>" ${V3D_MOYA_HIP_CODE_OBJECTS} ${V3D_MOYA_HIPRT_KERNELS}
		DESTINATION "${V3D_INSTALL_APP_DIR}")
	if(WIN32)
		install(FILES "${V3D_MOYA_OIDN_HIP}" DESTINATION "${V3D_INSTALL_APP_DIR}")
	endif()
endfunction()
