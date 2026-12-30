# Fill in one app bundle with the libraries its programs load, Vulkan's loader and its driver. Run
# by the install once for each bundle, after its programs are in place.
#
# The libraries are found by reading the build's programs, whose run paths lead to vcpkg's
# directory. Each one is copied under the name it is loaded by, with no links to it, into
# Contents/Frameworks, where the installed programs' run path leads.
#
# @param V3D_BUNDLE_CONTENTS the bundle's Contents directory, relative to the prefix
# @param V3D_BUNDLE_PROGRAMS the build's programs that the bundle holds
# @param V3D_BUNDLE_MODULES the build's modules that they load while running
# @param V3D_BUNDLE_DRIVER KosmicKrisp's library
# @param V3D_LIBRARY_DIRECTORY vcpkg's directory of libraries for the build's configuration
# @param CMAKE_INSTALL_PREFIX the install root, which holds the bundles

set(contents "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/${V3D_BUNDLE_CONTENTS}")
set(frameworks "${contents}/Frameworks")
set(resources "${contents}/Resources")

if(NOT V3D_BUNDLE_DRIVER)
	message(FATAL_ERROR "an app bundle carries a Vulkan driver: set V3D_VULKAN_DRIVER to KosmicKrisp's library, which scripts/portable/driver.sh fetches")
elseif(NOT EXISTS "${V3D_BUNDLE_DRIVER}")
	message(FATAL_ERROR "V3D_VULKAN_DRIVER names ${V3D_BUNDLE_DRIVER}, which does not exist")
endif()

# Vulkan's loader is opened by name while running, so no scan finds it. OpenUSD's libraries are
# opened as the plugins that name them are asked for, so a bundle that reads USD holds them all.
set(opened "${V3D_LIBRARY_DIRECTORY}/libvulkan.1.dylib")
if(V3D_BUNDLE_MODULES)
	file(GLOB usd "${V3D_LIBRARY_DIRECTORY}/libusd_*.dylib")
	if(NOT usd)
		message(FATAL_ERROR "no library of OpenUSD's is in ${V3D_LIBRARY_DIRECTORY}")
	endif()
	list(APPEND opened ${usd})
endif()

file(GET_RUNTIME_DEPENDENCIES
	EXECUTABLES ${V3D_BUNDLE_PROGRAMS}
	LIBRARIES ${opened}
	MODULES ${V3D_BUNDLE_MODULES} "${V3D_BUNDLE_DRIVER}"
	PRE_EXCLUDE_REGEXES "^/usr/lib/" "^/System/"
	RESOLVED_DEPENDENCIES_VAR resolved
	UNRESOLVED_DEPENDENCIES_VAR unresolved)
if(unresolved)
	message(FATAL_ERROR "the programs of ${V3D_BUNDLE_CONTENTS} load libraries that were not found: ${unresolved}")
endif()

# A library from anywhere else, such as one of Homebrew's, is one the machine happens to have
file(REAL_PATH "${V3D_LIBRARY_DIRECTORY}" packages)
foreach(file IN LISTS resolved)
	file(REAL_PATH "${file}" real)
	cmake_path(IS_PREFIX packages "${real}" NORMALIZE packaged)
	if(NOT packaged)
		message(FATAL_ERROR "the programs of ${V3D_BUNDLE_CONTENTS} load ${file}, which is not one of vcpkg's libraries in ${V3D_LIBRARY_DIRECTORY}")
	endif()
endforeach()

# oneTBB opens its allocator by name while running, and goes without it when it is not there
set(allocators "")
if("${resolved}" MATCHES "/libtbb(_debug)?\\.[0-9.]+dylib")
	file(GLOB candidates "${V3D_LIBRARY_DIRECTORY}/libtbbmalloc*.dylib")
	foreach(file IN LISTS candidates)
		if(file MATCHES "/libtbbmalloc(_debug)?\\.[0-9]+\\.dylib$")
			list(APPEND allocators "${file}")
		endif()
	endforeach()
	list(LENGTH allocators count)
	if(NOT count EQUAL 1)
		message(FATAL_ERROR "one library of oneTBB's allocator was expected in ${V3D_LIBRARY_DIRECTORY}, and ${count} were found: ${allocators}")
	endif()
endif()

# An earlier install may have left a library the programs no longer load
file(REMOVE_RECURSE "${frameworks}")
file(MAKE_DIRECTORY "${frameworks}")
foreach(file IN LISTS opened resolved allocators ITEMS "${V3D_BUNDLE_DRIVER}")
	get_filename_component(name "${file}" NAME)
	if(NOT EXISTS "${frameworks}/${name}")
		message(STATUS "Installing: ${frameworks}/${name}")
		file(COPY_FILE "${file}" "${frameworks}/${name}")
		file(CHMOD "${frameworks}/${name}" PERMISSIONS
			OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
	endif()
endforeach()

# Vulkan's loader looks for drivers in this directory of the bundle's resources, and the manifest
# names the library relative to itself
get_filename_component(driver "${V3D_BUNDLE_DRIVER}" NAME)
file(WRITE "${resources}/vulkan/icd.d/libkosmickrisp_icd.json" "{
    \"file_format_version\": \"1.0.0\",
    \"ICD\": {
        \"library_path\": \"../../../Frameworks/${driver}\",
        \"api_version\": \"1.4.0\"
    }
}
")

# OpenUSD looks for its plugins beside its libraries, and a bundle keeps only code there, so a link
# leads to them
if(V3D_BUNDLE_MODULES)
	if(NOT EXISTS "${V3D_LIBRARY_DIRECTORY}/usd/plugInfo.json")
		message(FATAL_ERROR "OpenUSD's plugins are not in ${V3D_LIBRARY_DIRECTORY}/usd")
	endif()
	file(REMOVE_RECURSE "${resources}/usd")
	file(COPY "${V3D_LIBRARY_DIRECTORY}/usd" DESTINATION "${resources}")
	file(CREATE_LINK "../Resources/usd" "${frameworks}/usd" SYMBOLIC)
endif()
