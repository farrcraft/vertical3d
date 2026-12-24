# CMakeList.txt : Top-level CMake project file, do global configuration
# and include sub-projects here.
#
set(CMAKE_VERBOSE_MAKEFILE ON)
cmake_minimum_required (VERSION 3.21)
cmake_policy(SET CMP0079 NEW)

# vcpkg installs the manifest's features when the project is declared, before the options below
# are, so a feature an option needs is asked for here from the option's cached value.
if(V3D_MOYA_HIP)
	list(APPEND VCPKG_MANIFEST_FEATURES "hip")
	# OIDN's port compiles its HIP device with the ROCm that compiles moya's kernels. vcpkg gives a
	# port only the environment variables it is told to keep, and keeps this one untracked.
	if(V3D_HIP_PATH)
		set(ENV{V3D_HIP_PATH} "${V3D_HIP_PATH}")
	else()
		set(ENV{V3D_HIP_PATH} "$ENV{HIP_PATH}")
	endif()
	set(ENV{VCPKG_KEEP_ENV_VARS} "V3D_HIP_PATH;$ENV{VCPKG_KEEP_ENV_VARS}")
endif()
if(V3D_MOYA_CUDA)
	list(APPEND VCPKG_MANIFEST_FEATURES "cuda")
	# OIDN's port compiles its CUDA device with the toolkit that compiles moya's programs, passed
	# untracked as ROCm is for the HIP device.
	if(V3D_CUDA_PATH)
		set(ENV{V3D_CUDA_PATH} "${V3D_CUDA_PATH}")
	else()
		set(ENV{V3D_CUDA_PATH} "$ENV{CUDA_PATH}")
	endif()
	set(ENV{VCPKG_KEEP_ENV_VARS} "V3D_CUDA_PATH;$ENV{VCPKG_KEEP_ENV_VARS}")
endif()
if(V3D_MOYA_OSL)
	list(APPEND VCPKG_MANIFEST_FEATURES "osl")
	# OSL's OptiX support, which compiles a group for the CUDA device, with the toolkit named above
	if(V3D_MOYA_CUDA)
		list(APPEND VCPKG_MANIFEST_FEATURES "osl-cuda")
	endif()
endif()

# The oldest macOS the tree runs on, which the macOS triplets build vcpkg's packages for too.
# Without it the compiler builds for the version of the SDK it finds, and the apps do not start on
# an older one. CMake reads it when the project is declared.
if(CMAKE_HOST_APPLE)
	set(CMAKE_OSX_DEPLOYMENT_TARGET "26.0" CACHE STRING "The oldest macOS the tree runs on")
endif()

# The version of the release this tree is building toward. It is a semantic version, and while
# its major number is 0 a minor release may break the api.
project ("vertical3d" VERSION 0.3.0)

# The root of this repository. Not CMAKE_SOURCE_DIR, which is the consumer's root once
# another project adds this one with add_subdirectory. Everything naming a file in this
# tree goes through this variable instead.
set(V3D_ROOT "${CMAKE_CURRENT_LIST_DIR}" CACHE INTERNAL "The root of the vertical3d tree")

# What a consumer of the api libraries does not want built. Both default on for a build of
# this repository and off for one that has nested it.
option(V3D_BUILD_APPS "Build the applications as well as the api libraries" ${PROJECT_IS_TOP_LEVEL})
option(V3D_BUILD_TESTS "Build the Boost.Test suites and register them with ctest" ${PROJECT_IS_TOP_LEVEL})
# moya needs neither a window nor a device, so a build of the api libraries alone can add it.
option(V3D_BUILD_MOYA "Build moya and its suite, also when the other apps are off" OFF)
# moya carries light as four sampled wavelengths. An RGB build carries three ACEScg channels
# instead, so that a picture can be compared with the spectral one.
option(V3D_MOYA_RGB "Build moya's colour as three ACEScg channels rather than four wavelengths" OFF)
# moya renders on AMD GPUs through HIP when this is on. The build then needs ROCm, whose clang
# compiles the GPU's kernels, at V3D_HIP_PATH, which is HIP_PATH unless it is set.
option(V3D_MOYA_HIP "Build moya's HIP back end, which renders on AMD GPUs" OFF)
# moya renders on NVIDIA GPUs through CUDA and OptiX when this is on. The build then needs the
# CUDA toolkit, whose nvcc compiles the GPU's programs, at V3D_CUDA_PATH, which is CUDA_PATH unless
# it is set.
option(V3D_MOYA_CUDA "Build moya's CUDA back end, which renders on NVIDIA GPUs" OFF)
# moya runs shaders written in Open Shading Language when this is on. The build then installs OSL,
# with LLVM, through the manifest's osl feature.
option(V3D_MOYA_OSL "Build moya's support for shaders written in Open Shading Language" OFF)
# moya's Hydra render delegate is built for Blender too, as the add-on moya_blender, when this
# names a checkout of Blender's prebuilt libraries for Windows at the tag of a release. The case
# that renders through it runs Blender from V3D_BLENDER, and is left out when that is empty.
set(V3D_BLENDER_LIBRARIES "" CACHE PATH "Blender's prebuilt libraries for Windows, which moya's add-on for Blender is built against, or empty")
set(V3D_BLENDER "" CACHE FILEPATH "Blender's executable, which the add-on's case renders through, or empty")

# A release build shows the bare version. Any other build adds the commit it was built from, so
# a bug report names it.
option(V3D_RELEASE "Build a release, whose version is the bare number" OFF)
# A release candidate's version adds its pre-release part, such as rc.1, after the number.
set(V3D_PRERELEASE "" CACHE STRING "A release candidate's pre-release part, such as rc.1, or empty")

# Which api libraries to build. A consumer names the ones it links, and gets those and the
# libraries they depend on. Nothing else is added, and no package outside that set is looked
# for, so an app that uses only v3d::image does not need the Vulkan SDK. The manifest that
# expands this list is cmake/v3dApiLibraries.cmake.
set(V3D_LIBRARIES "all" CACHE STRING "The api libraries to build, or \"all\"")

# C++23, which CMake gives MSVC as /std:c++latest. Set the standard here, not the flag. glm
# and EnTT require cxx_std_17, and MSVC reports D9025 when a command line names two standards.
# With the standard set through CMake, the command line names only the newer one.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Every flag is spelled for the compiler that reads it. MSVC's spelling is a file name to Clang
# and GCC, so a flag given to every compiler stops every compiler but MSVC. Each MSVC flag has
# the flag that means the same to Clang and GCC beside it, or a note that they need none.
# clang-cl reads MSVC's spellings, and CMake sets MSVC for it too.
if(MSVC)
	# standard conformance. Clang and GCC conform by default
	add_compile_options("/permissive-")

	# CMake seeds CMAKE_CXX_FLAGS with /W3, and MSVC reports D9025 for a command line that
	# names two warning levels, so the default has to come out before /W4 goes in.
	string(REGEX REPLACE "/W[0-4]" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	add_compile_options("/W4")

	# CMake seeds CMAKE_CXX_FLAGS with /GR and /EHsc too. moya's kernel target compiles without
	# exceptions or RTTI, and turning a seeded flag off draws D9025, so both come out here. RTTI
	# is MSVC's default without /GR. /EHsc goes back on every target but one that sets
	# V3D_KERNEL.
	string(REGEX REPLACE "/GR( |$)" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	string(REGEX REPLACE "/EHsc( |$)" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	add_compile_options("$<$<NOT:$<BOOL:$<TARGET_PROPERTY:V3D_KERNEL>>>:/EHsc>")

	# C4062 (an enumerator a switch does not handle) is off at /W4, so turn it on. A switch
	# over an enum lists every enumerator and has no default label. When an enumerator is
	# added, the warning names every switch that has to handle it. A switch with a default
	# label is not reported.
	add_compile_options("/w14062")

	# no multiply and add is fused into one rounding, so every compiler rounds alike. cl fuses
	# only under /fp:contract or /fp:fast, which the tree never gives. clang-cl takes Clang's
	# flag through /clang:
	if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
		add_compile_options("/clang:-ffp-contract=off")
	endif()
else()
	# the warnings /W4 asks MSVC for. -Wall carries -Wswitch, which is C4062
	add_compile_options("-Wall" "-Wextra")
	# no multiply and add is fused into one rounding, as MSVC fuses none. Clang fuses by default
	# where the target has a fused instruction, as arm64 does, and its results then differ from
	# the other builds' in the last bits
	add_compile_options("-ffp-contract=off")
	# The tree's initializers leave out the fields whose members have a default, or which are to be
	# zero. -Wextra reports each field left out, under Clang only in a designated initializer and
	# under GCC in any. MSVC reports neither.
	if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
		add_compile_options("-Wno-missing-designated-field-initializers")
	elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
		add_compile_options("-Wno-missing-field-initializers")
	endif()
endif()

# The static analysis gates. /WX is on only when this project is the top level one. A
# consumer that nests this tree builds it with its own toolset, and a warning that a newer
# compiler adds must not stop that consumer's build.
#
# The two analysers are off by default even here. Each takes several times as long as a plain
# compile of the tree, so they are run over a finished change rather than on every build.
option(V3D_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ${PROJECT_IS_TOP_LEVEL})
option(V3D_ANALYZE "Run MSVC's /analyze static analysis with the compiler" OFF)
option(V3D_CLANG_TIDY "Run clang-tidy over every source the compiler builds" OFF)

if(V3D_WARNINGS_AS_ERRORS)
	if(MSVC)
		add_compile_options("/WX")
	else()
		add_compile_options("-Werror")
	endif()
endif()

# /analyze's findings are the C6xxx and C26xxx numbers, and they reach /WX like any other
# warning. External headers are skipped: CMake gives an imported target's include directories
# to MSVC as /external:I, and /analyze:external- stops the analyser walking into them. Without
# it, a boost or glm header costs more analysis time than the whole tree, and the analyser
# reports findings in code this repository does not own. /analyze:external- is not the
# default, so it must be stated.
if(V3D_ANALYZE)
	if(NOT MSVC)
		message(FATAL_ERROR "V3D_ANALYZE runs MSVC's /analyze, which only MSVC has. Use V3D_CLANG_TIDY with another compiler.")
	endif()
	add_compile_options("/analyze" "/analyze:external-")
endif()

# The check list is .clang-tidy at the root of the tree. CMAKE_CXX_CLANG_TIDY is read when a
# target is created, so this has to precede the add_subdirectory calls below. CMake passes
# --driver-mode=cl for an MSVC build itself.
#
# /EHsc is repeated to clang-tidy rather than left to the compile command it is already on.
# CMake writes a system include directory as the joined -external:I<dir>, but clang-cl accepts
# only the separated form. clang-tidy silently drops that option and every option after it, so
# the /EHsc on the command line never reaches the parser. Every source that throws then fails
# with "cannot use 'throw' with exceptions disabled". An --extra-arg-before is placed ahead of
# the command, which is the only position that survives.
if(V3D_CLANG_TIDY)
	find_program(V3D_CLANG_TIDY_EXECUTABLE NAMES clang-tidy REQUIRED)
	set(CMAKE_CXX_CLANG_TIDY "${V3D_CLANG_TIDY_EXECUTABLE}" "--quiet")
	# only for MSVC's command lines. Clang and GCC enable exceptions by default, and drop
	# nothing from theirs
	if(MSVC)
		list(APPEND CMAKE_CXX_CLANG_TIDY "--extra-arg-before=/EHsc")
	endif()
	# One switch decides whether a finding stops the build, whichever analyser made it.
	# Without this, clang-tidy prints a finding and the build carries on.
	if(V3D_WARNINGS_AS_ERRORS)
		list(APPEND CMAKE_CXX_CLANG_TIDY "--warnings-as-errors=*")
	endif()
endif()

# The sanitizers check what the code does when it runs, where the analysers above read it.
# Under MSVC a Debug build is optimised. moya's suite renders pictures, and unoptimised code
# runs it about ten times slower than Release. The Debug runtime, the iterator checks and the
# asserts stay. /RTC1 comes out, because the compiler refuses it beside /O2.
#
# A Debug link is not incremental. An incremental link against a static library that was just
# rebuilt can fail with LNK1235 or LNK1163 although the library is sound, and a consumer it does
# link can keep running the library's old code.
if(MSVC)
	foreach(lang C CXX)
		string(REGEX REPLACE "/Od( |$)" "/O2\\1" CMAKE_${lang}_FLAGS_DEBUG "${CMAKE_${lang}_FLAGS_DEBUG}")
		string(REGEX REPLACE "/Ob0( |$)" "/Ob2\\1" CMAKE_${lang}_FLAGS_DEBUG "${CMAKE_${lang}_FLAGS_DEBUG}")
		string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_${lang}_FLAGS_DEBUG "${CMAKE_${lang}_FLAGS_DEBUG}")
	endforeach()
	foreach(kind EXE SHARED MODULE)
		string(REGEX REPLACE "/INCREMENTAL( |$)" "/INCREMENTAL:NO\\1" CMAKE_${kind}_LINKER_FLAGS_DEBUG "${CMAKE_${kind}_LINKER_FLAGS_DEBUG}")
	endforeach()
endif()

# MSVC's dynamic debugging compiles an unoptimised copy of each function beside the optimised
# one. Visual Studio's debugger runs the copy of a function it steps into, so optimised code
# steps like unoptimised code. The compiler, the librarian and the linker each take the flag.
# It needs incremental linking off, as every Debug link already is. Only cl.exe has it, so
# clang-cl and the analysis builds leave it off.
option(V3D_DYNAMIC_DEBUGGING "Build with MSVC's dynamic debugging, so the debugger steps through optimised code as unoptimised" OFF)

if(V3D_DYNAMIC_DEBUGGING)
	if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
		message(FATAL_ERROR "V3D_DYNAMIC_DEBUGGING is MSVC's /dynamicdeopt, which only cl.exe has. Leave it off.")
	endif()
	add_compile_options("$<$<AND:$<CONFIG:Debug>,$<COMPILE_LANGUAGE:C,CXX>>:/dynamicdeopt>")
	foreach(kind EXE SHARED MODULE)
		string(APPEND CMAKE_${kind}_LINKER_FLAGS_DEBUG " /DYNAMICDEOPT")
	endforeach()
	string(APPEND CMAKE_STATIC_LINKER_FLAGS_DEBUG " /DYNAMICDEOPT")
endif()

# AddressSanitizer reports an out of bounds access, a use after free and a leak, and on Clang
# and GCC the undefined behaviour sanitizer reports overflow, misalignment and bad shifts. A
# report fails the program, so a test that triggers one fails. Only the tree is instrumented,
# not the vcpkg packages.
#
# MSVC has AddressSanitizer alone. It does not work with the run-time checks or incremental
# linking, and the Debug flags above already leave both out.
option(V3D_SANITIZE "Build with AddressSanitizer, and the undefined behaviour sanitizer where the compiler has one" OFF)
# libFuzzer drives each fuzz target with generated input, guided by the coverage this
# instrumentation records. It needs Clang. Without it a fuzz target still builds, and runs the
# files it is given once each.
option(V3D_FUZZ "Build the fuzz targets with libFuzzer, and instrument the tree for it" OFF)

if(V3D_SANITIZE)
	if(MSVC)
		add_compile_options("/fsanitize=address")
		# The standard library marks the unused capacity of a string or a vector so that a read
		# of it is reported. The vcpkg packages are not instrumented, so a string that one of
		# their DLLs grows keeps the old marks, and the next read of it is a false report.
		add_compile_definitions("_DISABLE_STRING_ANNOTATION" "_DISABLE_VECTOR_ANNOTATION")
	else()
		# vptr checks a polymorphic object's dynamic type through its RTTI. thorvg is built without
		# RTTI, so a class of its that this tree derives from or casts has no type information to
		# link against.
		add_compile_options("-fsanitize=address,undefined" "-fno-sanitize=vptr" "-fno-sanitize-recover=undefined" "-fno-omit-frame-pointer")
		# Unoptimised code under both sanitizers runs about four times slower than a Debug build,
		# so a Debug build is optimised a little. -O1 keeps every check, and the frame pointer
		# keeps each report's stack whole.
		add_compile_options("$<$<CONFIG:Debug>:-O1>")
		add_link_options("-fsanitize=address,undefined")
	endif()
endif()

if(V3D_FUZZ)
	if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR MSVC)
		message(FATAL_ERROR "V3D_FUZZ builds with libFuzzer, which needs Clang. Leave it off, and the fuzz targets run the files they are given.")
	endif()
	add_compile_options("-fsanitize=fuzzer-no-link")
	add_link_options("-fsanitize=fuzzer-no-link")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/cmake/v3dApiLibraries.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/v3dDependencies.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/v3dHelpers.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/cmake/v3dInstall.cmake")

# The apps between them link every api library, directly or through another, so they need the
# whole api. A consumer that narrows the selection and leaves the apps on has asked for two
# things that contradict, and configure fails. The tests do not: each library's suite links
# only that library's closure, so a narrowed selection with the tests on builds the suites of
# the libraries it selected.
if(V3D_BUILD_APPS AND NOT V3D_LIBRARIES STREQUAL "all")
	message(FATAL_ERROR
		"V3D_LIBRARIES names a subset, but V3D_BUILD_APPS is on and the apps need the whole "
		"api. Set it OFF, or leave V3D_LIBRARIES as \"all\".")
endif()

if(V3D_LIBRARIES STREQUAL "all")
	set(V3D_LIBRARIES ${V3D_API_LIBRARIES})
endif()

# The api libraries moya and its suite link, added to a narrowed selection that builds moya.
if(V3D_BUILD_MOYA)
	list(APPEND V3D_LIBRARIES asset colour image image_production log material material_materialx rib type version)
	list(REMOVE_DUPLICATES V3D_LIBRARIES)
endif()

v3d_api_closure()
v3d_find_packages(${V3D_API_PACKAGES})
list(JOIN V3D_API_BUILD " " v3d_summary)
message(STATUS "vertical3d api: ${v3d_summary}")
list(JOIN V3D_API_PACKAGES " " v3d_summary)
message(STATUS "vertical3d packages: Boost ${v3d_summary}")

if(V3D_BUILD_TESTS)
	enable_testing()
endif()

# Include sub-projects
add_subdirectory("api")

if(V3D_BUILD_APPS OR V3D_BUILD_MOYA)
	add_subdirectory("moya")
endif()

if(V3D_BUILD_APPS)
	add_subdirectory("demos")
	# A game reads its assets as they are, so neither the production image formats nor colour
	# management is in its build.
	foreach(v3d_game IN ITEMS pong tetris voxel odyssey diorama)
		v3d_refuse_links(${v3d_game} v3dlib_image_production v3dlib_colour)
	endforeach()
	add_subdirectory("vertical3d")
	add_subdirectory("imagetool")
	v3d_install_release()
	v3d_package_release()
endif()
