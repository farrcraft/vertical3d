# The functions every target in the tree is built with. Separate from v3dDependencies.cmake
# so a consumer can include these without re-running the package resolution.
#
# Paths into this repository go through V3D_ROOT rather than CMAKE_SOURCE_DIR, which names
# the consumer's root once another project adds this one with add_subdirectory.

# Every library under api/ is declared with this, which gives it the three things a target
# has to carry to be linkable from outside this tree:
#
#  - an include root, so every file, in a consumer or in this repository, names a header
#    from the repository root, as in #include <api/image/Image.h>. The root is the
#    repository, not api/. The prefix then shows which repository a header came from, and
#    names like <type/Camera.h> stay off every consumer's search path.
#    There is no INSTALL_INTERFACE half, because the api is consumed as source and nothing
#    is installed.
#  - a v3d:: alias, which is the name a consumer links. It would stay the same if the api
#    were later shipped as an installed package.
#  - /EHsc and /utf-8 under MSVC, for the library and for whatever compiles its headers. A
#    consumer that compiles Logger.h without /utf-8 hits the static_assert in spdlog's
#    bundled fmt. Clang and GCC need neither: they enable exceptions, and read and write
#    UTF-8, by default.
function(v3d_add_api_library name)
	set(target "v3dlib_${name}")
	add_library(${target} ${ARGN})
	add_library(v3d::${name} ALIAS ${target})
	target_include_directories(${target} PUBLIC $<BUILD_INTERFACE:${V3D_ROOT}>)
	if(MSVC)
		target_compile_options(${target} PUBLIC /EHsc /utf-8)
	endif()
	# Most libraries name boost in a header, if only for shared_ptr, so every one is given
	# the headers.
	target_link_libraries(${target} PUBLIC Boost::headers)
endfunction()

# Every target of the tree's that a target links, directly or through another. vcpkg's packages are
# imported targets, which are left out. Call it once the target's libraries are linked.
#
# @param target the target
# @param out_var set to the targets it links, by their own names rather than their aliases
function(v3d_link_closure target out_var)
	set(pending "${target}")
	set(seen "")
	while(pending)
		list(POP_FRONT pending current)
		get_target_property(type ${current} TYPE)
		set(libraries "")
		if(NOT type STREQUAL "INTERFACE_LIBRARY")
			get_target_property(linked ${current} LINK_LIBRARIES)
			if(linked)
				list(APPEND libraries ${linked})
			endif()
		endif()
		get_target_property(interface ${current} INTERFACE_LINK_LIBRARIES)
		if(interface)
			list(APPEND libraries ${interface})
		endif()
		foreach(library IN LISTS libraries)
			# a static library names its private libraries as $<LINK_ONLY:...>
			string(REGEX REPLACE "^\\$<LINK_ONLY:(.*)>$" "\\1" library "${library}")
			if(NOT TARGET "${library}")
				continue()
			endif()
			get_target_property(aliased ${library} ALIASED_TARGET)
			if(aliased)
				set(library "${aliased}")
			endif()
			get_target_property(imported ${library} IMPORTED)
			if(imported OR library IN_LIST seen)
				continue()
			endif()
			list(APPEND seen "${library}")
			list(APPEND pending "${library}")
		endforeach()
	endwhile()
	set(${out_var} "${seen}" PARENT_SCOPE)
endfunction()

# Compile every static library of the tree's that a shared library or a module links, directly or
# through another, position independent. A shared library links the tree's static libraries in,
# and on Linux those have to be compiled position independent, which they are not by default.
# vcpkg's packages already are, so imported targets are left alone. Call it once the target's
# libraries are linked.
#
# @param target the shared library or module
function(v3d_position_independent target)
	v3d_link_closure(${target} libraries)
	foreach(library IN LISTS libraries)
		get_target_property(kind ${library} TYPE)
		if(kind STREQUAL "STATIC_LIBRARY" OR kind STREQUAL "OBJECT_LIBRARY")
			set_target_properties(${library} PROPERTIES POSITION_INDEPENDENT_CODE ON)
		endif()
	endforeach()
endfunction()

# Export no symbol from a module that a program loads by its path, but for the functions named. Plug
# finds no symbol of hdMoya, and libmoya finds one function of moya_osl. The module's other
# functions, and those of the static libraries linked into it, stay private to it.
#
# A process may hold a static library twice, once in the program and once in a module it loads, as
# moya and hdMoya both hold OpenEXR and OpenVDB, and moya_osl holds OpenEXR too. macOS binds an
# ordinary function to the image that calls it, but binds a template's or an inline function to the
# first image that exports one. A module's copy of a library then runs partly in the program's copy:
# it fills the program's registry of types and looks in its own, which is empty. A module that
# exports none of its libraries' functions runs its own copies throughout.
#
# Values still cross between the module and the libraries it shares with the program, such as
# OpenUSD's. Both platforms compare the types of such values by name, so no type information has to
# be exported.
#
# Windows exports nothing that is not marked, so it needs nothing.
#
# @param target the module
# @param ARGN the functions it exports, each of C linkage and with default visibility
function(v3d_private_symbols target)
	set(exports "${CMAKE_CURRENT_BINARY_DIR}/${target}.exports")
	if(APPLE)
		if(ARGN)
			# macOS puts an underscore before the name of a C function
			list(TRANSFORM ARGN PREPEND "_" OUTPUT_VARIABLE names)
			list(JOIN names "\n" names)
			file(CONFIGURE OUTPUT "${exports}" CONTENT "${names}\n" @ONLY)
			set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${exports}")
		else()
			set(exports "/dev/null")
		endif()
		target_link_options(${target} PRIVATE "LINKER:-exported_symbols_list,${exports}")
	elseif(NOT WIN32)
		if(ARGN)
			list(JOIN ARGN "; " names)
			file(CONFIGURE OUTPUT "${exports}" CONTENT "{ global: ${names}; local: *; };\n" @ONLY)
		else()
			set(exports "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/NoExports.map")
		endif()
		target_link_options(${target} PRIVATE "LINKER:--version-script,${exports}")
		set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${exports}")
	endif()
endfunction()

# Fail the configure when a target links any of the libraries named, directly or through another.
# Call it once the target's libraries are linked.
#
# @param target the target
# @param ARGN the libraries it may not link
function(v3d_refuse_links target)
	v3d_link_closure(${target} libraries)
	foreach(refused IN LISTS ARGN)
		if(refused IN_LIST libraries)
			message(FATAL_ERROR "${target} links ${refused}, directly or through another library, and may not.")
		endif()
	endforeach()
endfunction()

# Copy a directory into a directory beside a target's executable, as a build rule that the
# directory's files are the inputs to. Test fixtures and an app's assets are copied this way.
#
# **Not a POST_BUILD step on the target.** POST_BUILD runs only when the target itself
# relinks, so an edited file would not be copied until the next relink. Until then the app or
# suite would keep reading the old copy while Ninja reports "no work to do".
#
# **The copy mirrors the source.** v3dMirror.cmake copies each file whose contents changed, and
# removes each file it copied before that the source no longer holds. A suite that lists a
# directory, such as moya's scenes, would otherwise find a file deleted from the tree. It removes
# only what it copied, so an app's own data can be copied inside the shared data's directory.
#
# The rule's output is the manifest of what was copied, because a generator cannot compare
# timestamps on a directory. CONFIGURE_DEPENDS re-globs when the build runs rather than only at
# configure time, so a file that is added or deleted, not just edited, is mirrored as well.
#
# The manifest is per configuration. A multi-config generator gives each configuration its own
# TARGET_FILE_DIR, and one shared manifest would leave the second configuration's copy unwritten.
# Deleting a copy does not bring it back on the next build, since the manifest is still newer than
# every source file. Deleting the manifest too, under the build directory's <config>/ beside the
# target's CMakeLists.txt, does.
#
# @param target the executable the directory is copied beside
# @param name what this copy is, which separates one call's manifest from another's
# @param source the directory to copy
# @param destination the directory to copy into, relative to the executable's directory
function(v3d_copy_directory target name source destination)
	file(GLOB_RECURSE files CONFIGURE_DEPENDS "${source}/*")
	set(copier "${target}_${name}_data")
	set(manifest "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/${copier}.files")
	set(script "${V3D_ROOT}/cmake/v3dMirror.cmake")
	# A deleted file leaves every remaining input older than the manifest, so the rule would not
	# run. The list of source files is an input too, written only when it changes.
	set(sources "${CMAKE_CURRENT_BINARY_DIR}/${copier}.sources")
	list(JOIN files "\n" listed)
	set(written "")
	if(EXISTS "${sources}")
		file(READ "${sources}" written)
	endif()
	if(NOT written STREQUAL "${listed}\n")
		file(WRITE "${sources}" "${listed}\n")
	endif()
	add_custom_command(OUTPUT "${manifest}"
		COMMAND ${CMAKE_COMMAND} "-DSOURCE=${source}" "-DDESTINATION=$<TARGET_FILE_DIR:${target}>/${destination}"
			"-DMANIFEST=${manifest}" -P "${script}"
		DEPENDS ${files} "${sources}" "${script}"
		COMMENT "Copying ${name} for ${target}"
		VERBATIM)
	add_custom_target(${copier} DEPENDS "${manifest}")
	add_dependencies(${target} ${copier})
	# Copies one inside another are chained in the order they were requested rather than left to
	# run at the same time, since nothing else orders them.
	get_target_property(previous ${target} V3D_LAST_DATA_TARGET)
	if(previous)
		add_dependencies(${copier} ${previous})
	endif()
	set_target_properties(${target} PROPERTIES V3D_LAST_DATA_TARGET ${copier})
endfunction()

# Copy a directory of assets into the data/ directory beside a target's executable, through
# v3d_copy_directory.
#
# @param target the executable the data is copied beside
# @param name what this set of data is, which separates one call's manifest from another's
# @param source the directory to copy
# @param ARGV3 optional: the directory under data/ to copy into. Without it the copy goes into
#        data/ itself, as a test's fixtures do
function(v3d_copy_data target name source)
	set(destination "data")
	if(ARGC GREATER 3)
		string(APPEND destination "/${ARGV3}")
	endif()
	v3d_copy_directory(${target} ${name} "${source}" "${destination}")
endfunction()

# Copy OpenUSD's plugins beside an executable that reads USD.
#
# OpenUSD reads usd/plugInfo.json beside its libraries, which names each plugin's directory
# under it, and stops at a breakpoint when it finds none. vcpkg copies the libraries beside each
# executable but not the plugins. It installs the plugins and that file beside the libraries, in
# bin/usd, which is copied whole. The source is found from the imported usd target, so a Debug
# build copies the debug plugins.
#
# usdMtlx is a plugin whose library is one of OpenUSD's own, which it loads to open a .mtlx file.
# A program that does not import it has no copy from vcpkg, so it is copied here with usdUI, which
# it loads. An OpenUSD built without MaterialX has no such target.
#
# @param target the executable that links v3dlib_interchange_usd, directly or not
function(v3d_copy_usd_plugins target)
	set(libraries)
	if(WIN32 AND TARGET usdMtlx)
		set(libraries COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:usdMtlx>" "$<TARGET_FILE:usdUI>"
			"$<TARGET_FILE_DIR:${target}>")
	endif()
	add_custom_command(TARGET ${target} POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_directory "$<TARGET_FILE_DIR:usd>/usd" "$<TARGET_FILE_DIR:${target}>/usd"
		${libraries}
		COMMENT "Copying OpenUSD's plugins for ${target}"
		VERBATIM)
endfunction()

# Copy another target's executable beside a target's own, for a target that runs it, with the
# shared libraries the program loads, which the target itself may not. The copy is a rule whose
# input is the executable, for the same reason v3d_copy_data's is. A POST_BUILD step would copy
# only when the target relinks, and leave an older build of the program beside it.
#
# @param target the executable that runs the program
# @param program the executable target it runs
function(v3d_copy_program target program)
	set(copier "${target}_${program}_program")
	set(stamp "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/${copier}.stamp")
	add_custom_command(OUTPUT "${stamp}"
		COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:${program}>" $<TARGET_RUNTIME_DLLS:${program}>
			"$<TARGET_FILE_DIR:${target}>"
		COMMAND ${CMAKE_COMMAND} -E touch "${stamp}"
		DEPENDS "$<TARGET_FILE:${program}>"
		COMMENT "Copying ${program} beside ${target}"
		COMMAND_EXPAND_LISTS
		VERBATIM)
	add_custom_target(${copier} DEPENDS "${stamp}")
	add_dependencies(${copier} ${program})
	add_dependencies(${target} ${copier})
endfunction()

# Assets shared by more than one app live in the root data/ directory, so there is one
# committed copy rather than one per app. v3d_add_shared_data copies them into the data/
# directory beside an app's executable. The engine resolves assets relative to the executable,
# so the destination has to be beside the exe rather than in the source tree.
function(v3d_add_shared_data target)
	v3d_copy_data(${target} shared "${V3D_ROOT}/data")
endfunction()

# An app's own assets are committed under <app>/data, and are copied into data/<executable>/
# beside the executable. The engine reads that directory first and the shared data/ after it,
# which is the layout an install has too, so the same directory is installed there. On macOS
# v3d_install_release installs it in the app's bundle.
function(v3d_add_app_data target)
	v3d_copy_data(${target} app "${CMAKE_CURRENT_SOURCE_DIR}/data" "$<TARGET_FILE_BASE_NAME:${target}>")
	if(APPLE)
		set_target_properties(${target} PROPERTIES V3D_APP_DATA "${CMAKE_CURRENT_SOURCE_DIR}/data")
		return()
	endif()
	install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/data/"
		DESTINATION "${V3D_INSTALL_APP_DIR}/data/$<TARGET_FILE_BASE_NAME:${target}>")
endfunction()

# An app's icon is an SVG. On Windows the build draws it into an .ico with appicon and embeds
# that in the executable as its first icon resource, which Explorer, shortcuts and the taskbar
# show. On macOS v3d_install_release draws it for the app's bundle. The window's own icon comes from
# the window config at run time, from the same SVG.
#
# The .ico and the resource script are written to the target's binary directory. The script
# compiles again when the .ico changes, because the resource compiler does not track it.
#
# @param target the executable the icon is embedded in
# @param svg the icon's SVG, relative to the calling directory
function(v3d_add_app_icon target svg)
	if(APPLE)
		set_target_properties(${target} PROPERTIES V3D_APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/${svg}")
	endif()
	if(NOT WIN32)
		return()
	endif()
	set(source "${CMAKE_CURRENT_SOURCE_DIR}/${svg}")
	set(icon "${CMAKE_CURRENT_BINARY_DIR}/${target}.ico")
	set(script "${CMAKE_CURRENT_BINARY_DIR}/${target}_icon.rc")
	add_custom_command(OUTPUT "${icon}"
		COMMAND appicon "${source}" "${icon}"
		DEPENDS appicon "${source}"
		COMMENT "Drawing ${target}'s icon"
		VERBATIM)
	file(GENERATE OUTPUT "${script}" CONTENT "1 ICON \"${icon}\"\n")
	set_source_files_properties("${script}" PROPERTIES OBJECT_DEPENDS "${icon}")
	target_sources(${target} PRIVATE "${script}" "${icon}")
endfunction()

# The seconds a ctest test may run before ctest ends it, with the programs it started, and reports
# a failure. A test that hangs would otherwise run until someone ended it by hand. The limit is
# about three times what the slowest suite takes in the slowest CI job. Configure a build that is
# slower still, such as one under a sanitizer on a slow machine, with a larger one.
set(V3D_TEST_TIMEOUT 1800 CACHE STRING "The seconds a ctest test may run before it is ended and fails")

# Give a ctest test the time limit. Every add_test in the tree is followed by this. ctest's
# --timeout does not change the limit, since it applies only to a test that has none.
#
# @param name the ctest test
function(v3d_limit_test name)
	set_tests_properties(${name} PROPERTIES TIMEOUT "${V3D_TEST_TIMEOUT}")
endfunction()

# A suite too slow to run as one ctest test is split into parts, each a ctest test of its own,
# so ctest can run them at once and reports each one's time. The parts are declared before the
# suite's v3d_add_test, which registers them in place of the whole suite.
#
#   v3d_test_parts(<lib> PART <name> [RENDERS] CASES <pattern>... [PART ...])
#
# Each part is the ctest test <lib>_<name>, labelled <lib>, and also renders when it is marked
# RENDERS. It runs the units at the suite's top level that its patterns match: each a case's or a
# Boost.Test suite's name, with a * at its start, its end or both, as Boost.Test's --run_test
# reads it. A Boost.Test suite runs whole. The test <lib>_parts, labelled <lib> too, fails when
# any unit is matched by no part or by more than one, so a case added under a new name cannot go
# unrun.
function(v3d_test_parts lib)
	set(parts "")
	set(part "")
	set(expecting "")
	foreach(argument IN LISTS ARGN)
		if(argument STREQUAL "PART")
			set(expecting "name")
		elseif(expecting STREQUAL "name")
			set(part "${argument}")
			list(APPEND parts "${part}")
			set(renders_${part} FALSE)
			set(cases_${part} "")
			set(expecting "")
		elseif(part STREQUAL "")
			message(FATAL_ERROR "v3d_test_parts(${lib}): \"${argument}\" comes before the first PART")
		elseif(argument STREQUAL "RENDERS")
			set(renders_${part} TRUE)
		elseif(argument STREQUAL "CASES")
			set(expecting "cases")
		elseif(expecting STREQUAL "cases")
			list(APPEND cases_${part} "${argument}")
		else()
			message(FATAL_ERROR "v3d_test_parts(${lib}): \"${argument}\" in part ${part} is neither RENDERS nor CASES")
		endif()
	endforeach()
	if("${parts}" STREQUAL "")
		message(FATAL_ERROR "v3d_test_parts(${lib}) names no PART")
	endif()
	set_property(GLOBAL PROPERTY V3D_TEST_PARTS_${lib} "${parts}")
	foreach(part IN LISTS parts)
		if(cases_${part} STREQUAL "")
			message(FATAL_ERROR "v3d_test_parts(${lib}): part ${part} names no CASES")
		endif()
		set_property(GLOBAL PROPERTY V3D_TEST_PART_${lib}_${part}_RENDERS "${renders_${part}}")
		set_property(GLOBAL PROPERTY V3D_TEST_PART_${lib}_${part}_CASES "${cases_${part}}")
	endforeach()
endfunction()

# A suite that writes glTF files puts them in "written" beside its executable, and the Khronos
# glTF validator checks each one after the suite has run, as the ctest test <lib>_gltf_valid.
# The validator is a development dependency that npm ci installs. Without node or the package
# the check is not added, and configure says so.
function(v3d_validate_gltf lib)
	find_program(V3D_NODE node)
	if(NOT V3D_NODE OR NOT EXISTS "${V3D_ROOT}/node_modules/gltf-validator/package.json")
		message(STATUS "The glTF files the ${lib} suite writes are not validated: it needs node and npm ci's packages")
		return()
	endif()
	set_tests_properties(${lib} PROPERTIES FIXTURES_SETUP ${lib}_gltf_written)
	add_test(NAME ${lib}_gltf_valid
		COMMAND "${V3D_NODE}" "${V3D_ROOT}/api/interchange/tests/validate.ts" written
		WORKING_DIRECTORY $<TARGET_FILE_DIR:v3dtest_${lib}>)
	set_tests_properties(${lib}_gltf_valid PROPERTIES FIXTURES_REQUIRED ${lib}_gltf_written)
	v3d_limit_test(${lib}_gltf_valid)
endfunction()

# Tests live next to the library they cover, in api/<lib>/tests, and each directory builds
# one Boost.Test binary. v3d_add_test wires up what every one of them needs: the framework,
# /EHsc and /utf-8 under MSVC, and a working directory beside the executable. The framework's
# imported target carries BOOST_TEST_DYN_LINK, since vcpkg builds boost shared. /utf-8 is required
# wherever spdlog's bundled fmt is compiled. The working directory lets a test's data files
# resolve the same way an app's do. Run them with ctest --test-dir out/build/<config>.
#
# The suite is one ctest test named <lib>, or the parts v3d_test_parts declared for it. Each has
# the time limit v3d_limit_test gives.
function(v3d_add_test lib)
	set(target "v3dtest_${lib}")
	add_executable(${target} ${ARGN})
	target_link_libraries(${target} PRIVATE Boost::unit_test_framework)
	# A suite includes headers by their path from the repository root. An api library gives
	# the root PUBLIC. An app suite also compiles the app's own sources, which include each
	# other by that path. The root is therefore named here, not left to a link.
	target_include_directories(${target} PRIVATE ${V3D_ROOT})
	if(MSVC)
		target_compile_options(${target} PRIVATE /EHsc /utf-8)
	endif()
	# Boost.Test's CRT leak check reports at exit, before spdlog's global registry is torn
	# down, so any test that builds a Logger reports the same permanent false positive.
	get_property(parts GLOBAL PROPERTY V3D_TEST_PARTS_${lib})
	if("${parts}" STREQUAL "")
		add_test(NAME ${lib} COMMAND ${target} --detect_memory_leaks=0 WORKING_DIRECTORY $<TARGET_FILE_DIR:${target}>)
		v3d_limit_test(${lib})
		return()
	endif()
	# Each part's patterns go to the coverage check as name=pattern,pattern, with the parts apart
	# at a bar, since a semicolon would split the argument
	set(described "")
	foreach(part IN LISTS parts)
		get_property(cases GLOBAL PROPERTY V3D_TEST_PART_${lib}_${part}_CASES)
		get_property(renders GLOBAL PROPERTY V3D_TEST_PART_${lib}_${part}_RENDERS)
		set(filters "")
		foreach(pattern IN LISTS cases)
			list(APPEND filters "--run_test=${pattern}")
		endforeach()
		add_test(NAME ${lib}_${part} COMMAND ${target} --detect_memory_leaks=0 ${filters} WORKING_DIRECTORY $<TARGET_FILE_DIR:${target}>)
		set(labels ${lib})
		if(renders)
			list(APPEND labels renders)
		endif()
		set_tests_properties(${lib}_${part} PROPERTIES LABELS "${labels}")
		v3d_limit_test(${lib}_${part})
		string(REPLACE ";" "," joined "${cases}")
		if(described STREQUAL "")
			set(described "${part}=${joined}")
		else()
			set(described "${described}|${part}=${joined}")
		endif()
	endforeach()
	add_test(NAME ${lib}_parts
		COMMAND ${CMAKE_COMMAND} "-DEXECUTABLE=$<TARGET_FILE:${target}>" "-DPARTS=${described}" -P "${V3D_ROOT}/cmake/v3dTestParts.cmake"
		WORKING_DIRECTORY $<TARGET_FILE_DIR:${target}>)
	set_tests_properties(${lib}_parts PROPERTIES LABELS ${lib})
	v3d_limit_test(${lib}_parts)
endfunction()

# A fuzz target passes one input to a parser through LLVMFuzzerTestOneInput, the entry point
# libFuzzer calls. Each one is a ctest entry that runs its CORPUS once, file by file, so an
# input that once broke the parser keeps being checked by every build. With V3D_FUZZ the target
# links libFuzzer, and run with a corpus directory and no -runs it fuzzes until it finds a
# failure or is stopped. Without it the target links v3dFuzzMain.cxx, which only runs the files
# it is given.
#
#   v3d_add_fuzzer(<name> <source> LIBRARIES <target>... CORPUS <directory>...)
#
# The executable is v3dfuzz_<name>, and its ctest entry is fuzz_<name>, labelled fuzz.
function(v3d_add_fuzzer name source)
	cmake_parse_arguments(PARSE_ARGV 2 arg "" "" "LIBRARIES;CORPUS")
	set(target "v3dfuzz_${name}")
	add_executable(${target} ${source})
	target_include_directories(${target} PRIVATE ${V3D_ROOT})
	target_link_libraries(${target} PRIVATE ${arg_LIBRARIES})
	if(V3D_FUZZ)
		target_link_options(${target} PRIVATE "-fsanitize=fuzzer")
	else()
		target_sources(${target} PRIVATE "${V3D_ROOT}/cmake/v3dFuzzMain.cxx")
		target_link_libraries(${target} PRIVATE Boost::filesystem)
	endif()
	if(MSVC)
		target_compile_options(${target} PRIVATE /EHsc /utf-8)
	endif()
	add_test(NAME fuzz_${name} COMMAND ${target} -runs=0 ${arg_CORPUS})
	set_tests_properties(fuzz_${name} PROPERTIES LABELS fuzz)
	v3d_limit_test(fuzz_${name})
endfunction()

# A generator is a program the build runs to write a source file, such as a table it integrates
# or fits. Under GCC and Clang it is optimised in every configuration and left out of the
# sanitizers and the fuzzing instrumentation. Its output does not depend on either, since the
# kernel turns off floating-point contraction. A Debug build would otherwise wait on it: built in
# Debug under the sanitizers, a generator runs for most of an hour on four cores. The suites
# check the kernel code a generator runs, under the sanitizers.
#
# MSVC is left as it is. Its Debug run-time checks cannot be combined with /O2, and its
# generators take seconds in Debug.
#
# @param target the generator's executable
function(v3d_optimise_generator target)
	if(NOT MSVC)
		target_compile_options(${target} PRIVATE "-O2" "-fno-sanitize=all")
	endif()
endfunction()

# Shaders are compiled to SPIR-V at build time and embedded in the library that draws with
# them. They are not shipped as data files. They belong to the engine, not to any app, so no
# app's data directory is the right place for them. glslc's -mfmt=c writes the module
# out as a C initialiser list, which the source includes into a uint32_t array.
#
# The tool is looked for here rather than at configure time, so that a build compiling no
# shader is not stopped by its absence.
#
# OUTPUT names the module something other than the source's file name, and DEFINES are passed
# to the preprocessor, so that one source compiled twice is two shaders rather than two copies
# of a source.
function(v3d_add_shader target source)
	cmake_parse_arguments(PARSE_ARGV 2 shader "" "OUTPUT" "DEFINES")
	if(NOT Vulkan_GLSLC_EXECUTABLE)
		find_program(Vulkan_GLSLC_EXECUTABLE NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin")
	endif()
	if(NOT Vulkan_GLSLC_EXECUTABLE)
		message(FATAL_ERROR "glslc was not found - it ships with the Vulkan SDK, which VULKAN_SDK should point at")
	endif()
	get_filename_component(name ${source} NAME)
	if(shader_OUTPUT)
		set(name ${shader_OUTPUT})
	endif()
	set(output "${CMAKE_CURRENT_BINARY_DIR}/shaders/${name}.inc")
	set(defines "")
	foreach(define IN LISTS shader_DEFINES)
		list(APPEND defines "-D${define}")
	endforeach()
	# glslc writes what the shader #included into a depfile, so an edit to a block several
	# shaders share rebuilds every one of them rather than only the file that was named here
	add_custom_command(
		OUTPUT ${output}
		COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
		COMMAND ${Vulkan_GLSLC_EXECUTABLE} --target-env=vulkan1.3 -O -mfmt=c ${defines} -MD -MF "${output}.d" -MT ${output}
			"${CMAKE_CURRENT_SOURCE_DIR}/${source}" -o ${output}
		DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${source}"
		DEPFILE "${output}.d"
		COMMENT "Compiling ${source} to SPIR-V as ${name}"
		VERBATIM)
	set_source_files_properties(${output} PROPERTIES HEADER_FILE_ONLY TRUE GENERATED TRUE)
	target_sources(${target} PRIVATE ${output})
	target_include_directories(${target} PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
endfunction()
