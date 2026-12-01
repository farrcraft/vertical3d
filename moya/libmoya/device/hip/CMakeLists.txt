# The HIP back end's kernels, compiled ahead of time by ROCm's clang into one code object for each
# GPU target. The rest of the tree is built by MSVC, and nothing here is a C++ target: each code
# object is the output of a custom command.

set(V3D_HIP_PATH "$ENV{HIP_PATH}" CACHE PATH "The ROCm whose clang compiles moya's HIP kernels")
set(V3D_MOYA_HIP_TARGETS "gfx10-3-generic;gfx11-generic;gfx12-generic" CACHE STRING "The GPU targets moya's HIP kernels are compiled for")

# A wheel of ROCm keeps its clang and device libraries under lib/llvm, and the HIP SDK's installer
# keeps them at its root.
find_program(V3D_HIP_CLANG NAMES clang++ PATHS "${V3D_HIP_PATH}/lib/llvm/bin" "${V3D_HIP_PATH}/bin" NO_DEFAULT_PATH)
find_path(V3D_HIP_DEVICE_LIBRARIES NAMES ockl.bc PATHS "${V3D_HIP_PATH}/lib/llvm/amdgcn/bitcode" "${V3D_HIP_PATH}/amdgcn/bitcode" NO_DEFAULT_PATH)
if(NOT V3D_HIP_CLANG OR NOT V3D_HIP_DEVICE_LIBRARIES)
	message(FATAL_ERROR "V3D_MOYA_HIP needs ROCm's clang and device libraries, which are not under V3D_HIP_PATH (${V3D_HIP_PATH})")
endif()

# ROCm's HIP runtime, which the GPU suite loads to run kernels with.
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

# Compiles a source of HIP kernels into one code object for each target in V3D_MOYA_HIP_TARGETS,
# named <name>_<target>.hsaco in the current binary directory. A function a kernel reaches that is
# not marked MOYA_KERNEL fails the compile.
#
# glm and NanoVDB are system headers, read from their targets when the build is generated, since
# glm's target is an alias. A compile for the device alone makes no dependency file from -MD, so
# the device's own compiler is asked for one, which lists the headers outside the system's.
#
# @param name the code objects' name
# @param source the source, compiled as HIP
# @param variable the variable set to the code objects' paths
function(v3d_moya_hip_kernels name source variable)
	set(includes "$<REMOVE_DUPLICATES:$<TARGET_PROPERTY:glm::glm,INTERFACE_INCLUDE_DIRECTORIES>;$<TARGET_PROPERTY:OpenVDB::nanovdb,INTERFACE_INCLUDE_DIRECTORIES>>")
	set(includes "-isystem$<JOIN:${includes},;-isystem>")
	set(outputs "")
	foreach(target IN LISTS V3D_MOYA_HIP_TARGETS)
		set(output "${CMAKE_CURRENT_BINARY_DIR}/${name}_${target}.hsaco")
		add_custom_command(OUTPUT "${output}"
			COMMAND "${V3D_HIP_CLANG}" ${V3D_MOYA_HIP_FLAGS} "--offload-arch=${target}" "${includes}"
				-Xclang -dependency-file -Xclang "${output}.d" -Xclang -MT -Xclang "${output}" -o "${output}" "${source}"
			DEPENDS "${source}"
			DEPFILE "${output}.d"
			COMMENT "Compiling ${name}'s HIP kernels for ${target}"
			COMMAND_EXPAND_LISTS
			VERBATIM)
		list(APPEND outputs "${output}")
	endforeach()
	set(${variable} "${outputs}" PARENT_SCOPE)
endfunction()

# The HIP device's kernels: every kernel function a device launches.
v3d_moya_hip_kernels(moya_hip "${CMAKE_CURRENT_SOURCE_DIR}/Kernels.cxx" kernels)
add_custom_target(moya_hip_kernels ALL DEPENDS ${kernels})
