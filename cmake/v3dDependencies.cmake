# Every third party package the tree uses, resolved for the api libraries actually being
# built rather than for all of them. v3dApiLibraries.cmake computes which packages those are.
#
# Separate from v3dHelpers.cmake so that including the helper functions does not re-run the
# resolution. A package search that runs twice in one configure can return different results.
#
# glm and EnTT are found explicitly. Their headers are also in the vcpkg include directory,
# but a library carries its own dependencies and must link them rather than rely on that
# directory being on its include path.

# Boost is the only package resolved whatever is selected: v3d_add_api_library links
# Boost::headers into every api library, so no selection avoids it. The components are all
# found in one call, because a second call naming a different component set re-searches
# rather than adding to the first.
#
# This resolves in config mode, not through FindBoost: vcpkg ships boost's own
# BoostConfig.cmake and its wrapper clears Boost_NO_BOOST_CMAKE, so FindBoost delegates and
# returns before it reads any of its own input variables. Boost_USE_STATIC_LIBS is one of
# those and has no effect here. The vcpkg triplet decides static or shared, and x64-windows is
# dynamic.
#
# The components are the compiled boost libraries the tree links, and nothing else. Each one
# is a `boost-*` port the manifest names in its own right rather than a piece of the `boost`
# metapackage. A component named here that the manifest does not install therefore fails the
# configure rather than resolving quietly. Only the test suites link the test framework, so a
# build without them, such as the Flatpak's, does not ask for it.
set(v3d_boost_components filesystem json program_options)
if(V3D_BUILD_TESTS)
	list(APPEND v3d_boost_components unit_test_framework)
endif()
find_package(Boost 1.76.0 REQUIRED COMPONENTS ${v3d_boost_components})

# The packages moya itself uses. They come from the manifest's moya feature, and are looked for
# only when moya is built. oneTBB schedules moya's CPU device. OpenEXR writes its pictures, with
# Imath's half type, OpenSubdiv evaluates subdivision surfaces, and MaterialX reads material
# documents. OIDN denoises pictures. OpenVDB reads grids, and NanoVDB holds them where kernel code
# reads them.
if(V3D_BUILD_APPS OR V3D_BUILD_MOYA)
	find_package(TBB CONFIG REQUIRED)
	find_package(Imath CONFIG REQUIRED)
	find_package(OpenEXR CONFIG REQUIRED)
	find_package(OpenSubdiv CONFIG REQUIRED)
	find_package(MaterialX CONFIG REQUIRED)
	find_package(OpenImageDenoise CONFIG REQUIRED)
	# OpenVDB installs a find module and no package configuration, so it resolves in module
	# mode. vcpkg's wrapper puts the module on the module path itself. Any other install keeps it
	# under lib/cmake/OpenVDB, beside the find modules it calls in turn, and that directory is on
	# the module path for this one search only.
	find_path(v3d_openvdb_modules FindOpenVDB.cmake PATH_SUFFIXES lib/cmake/OpenVDB share/openvdb)
	set(v3d_module_path ${CMAKE_MODULE_PATH})
	if(v3d_openvdb_modules)
		list(PREPEND CMAKE_MODULE_PATH ${v3d_openvdb_modules})
	endif()
	find_package(OpenVDB REQUIRED COMPONENTS openvdb nanovdb)
	set(CMAKE_MODULE_PATH ${v3d_module_path})
	# OpenUSD with its imaging, which moya's Hydra render delegate is built against: hd, the
	# render delegate's interface, hdsi, its scene index filters, and usdImaging, which turns a
	# stage into a scene index. The same package without imaging configures and fails at the
	# link, so its targets are checked here.
	find_package(pxr CONFIG REQUIRED)
	foreach(v3d_target IN ITEMS hd hdsi usdImaging)
		if(NOT TARGET ${v3d_target})
			message(FATAL_ERROR
				"OpenUSD has no ${v3d_target} target. moya needs OpenUSD built with its imaging, "
				"which the manifest's moya feature asks for as usd[imaging].")
		endif()
	endforeach()
endif()

# Resolve the named packages.
#
# A macro rather than a function: find_package creates its imported targets in the scope it
# runs in, and a function scope disappears when it returns. CMake 3.24 added
# find_package(... GLOBAL) for this, but the tree requires 3.21. Called from the root so that
# the targets are visible to the apps as well as to api/.
macro(v3d_find_packages)
	foreach(v3d_package IN ITEMS ${ARGN})
		if(v3d_package STREQUAL "cgltf")
			# a single header with no CMake config of its own, so there is no target to link
			# and the header has to be found by hand. interchange, interchange_gltf, interchange_rig
			# and asset_media each put this on their own include path, because the vcpkg include
			# directory is not on a global include path.
			find_path(V3D_CGLTF_INCLUDE_DIR NAMES "cgltf.h" REQUIRED)
		elseif(v3d_package STREQUAL "ICU")
			# FindICU, wrapped by vcpkg, makes one target per ICU library asked for. uc is the
			# common library, and data the library its rules and dictionaries are built into.
			find_package(ICU REQUIRED COMPONENTS uc data)
		elseif(v3d_package STREQUAL "JPEG")
			find_package(JPEG REQUIRED)
			# vcpkg's jpeg port is libjpeg-turbo, and its config carries the import libraries
			# that FindJPEG's variables name. A system's libjpeg, such as the Flatpak runtime's,
			# has no such config and needs none.
			find_package(libjpeg-turbo CONFIG QUIET)
		elseif(v3d_package STREQUAL "SDL3_mixer")
			# api/audio plays sound through SDL3_mixer.
			find_package(SDL3_mixer CONFIG REQUIRED)
		elseif(v3d_package STREQUAL "VulkanMemoryAllocator")
			# memory::Allocator suballocates through VMA. Header only, and it requires the
			# include directory holding vulkan.h, which Vulkan::Vulkan already carries.
			find_package(VulkanMemoryAllocator CONFIG REQUIRED)
		elseif(v3d_package STREQUAL "thorvg")
			# vcpkg's thorvg port installs pkg-config files and no CMake config, so the header
			# and the library are found by name and given a target here. A debug build links
			# the debug library.
			find_path(V3D_THORVG_INCLUDE_DIR NAMES "thorvg.h" PATH_SUFFIXES "thorvg-1" REQUIRED)
			find_library(V3D_THORVG_LIBRARY_RELEASE NAMES "thorvg-1" "thorvg" REQUIRED)
			find_library(V3D_THORVG_LIBRARY_DEBUG NAMES "thorvg-1" "thorvg"
				PATHS "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/lib" NO_DEFAULT_PATH)
			if(NOT TARGET thorvg::thorvg)
				add_library(thorvg::thorvg INTERFACE IMPORTED)
				target_include_directories(thorvg::thorvg INTERFACE "${V3D_THORVG_INCLUDE_DIR}")
				if(V3D_THORVG_LIBRARY_DEBUG)
					target_link_libraries(thorvg::thorvg INTERFACE
						"$<$<CONFIG:Debug>:${V3D_THORVG_LIBRARY_DEBUG}>"
						"$<$<NOT:$<CONFIG:Debug>>:${V3D_THORVG_LIBRARY_RELEASE}>")
				else()
					target_link_libraries(thorvg::thorvg INTERFACE "${V3D_THORVG_LIBRARY_RELEASE}")
				endif()
			endif()
		elseif(v3d_package STREQUAL "unofficial-sqlite3")
			# vcpkg's sqlite3 port provides only a config package, under this name. A system's
			# SQLite, such as the Flatpak runtime's, is found by CMake's own module, and given
			# the target name the libraries link.
			find_package(unofficial-sqlite3 CONFIG QUIET)
			if(NOT unofficial-sqlite3_FOUND)
				find_package(SQLite3 REQUIRED)
				if(NOT TARGET unofficial::sqlite3::sqlite3)
					add_library(unofficial::sqlite3::sqlite3 INTERFACE IMPORTED)
					target_link_libraries(unofficial::sqlite3::sqlite3 INTERFACE SQLite::SQLite3)
				endif()
			endif()
		elseif(v3d_package STREQUAL "qjs")
			# vcpkg installs quickjs-ng's package as qjs. quickjs-ng's own install, as in the
			# Flatpak, puts qjsConfig.cmake in a directory named quickjs, which find_package does
			# not search for a package named qjs, so the directory is found and named.
			find_package(qjs CONFIG QUIET)
			if(NOT qjs_FOUND)
				find_path(V3D_QUICKJS_CONFIG_DIR NAMES "qjsConfig.cmake" PATH_SUFFIXES "lib/cmake/quickjs" REQUIRED)
				find_package(qjs CONFIG REQUIRED PATHS "${V3D_QUICKJS_CONFIG_DIR}" NO_DEFAULT_PATH)
			endif()
		elseif(v3d_package STREQUAL "MaterialX")
			# moya's packages above find MaterialX when moya is built, and it is not searched twice.
			if(NOT MaterialX_FOUND)
				find_package(MaterialX CONFIG REQUIRED)
			endif()
		elseif(v3d_package STREQUAL "OpenColorIO")
			# OpenColorIO's own config package. api/colour converts between colour spaces through it.
			find_package(OpenColorIO CONFIG REQUIRED)
		elseif(v3d_package STREQUAL "OpenImageIO")
			# OpenImageIO's own config package. api/image/production reads and writes images
			# through it.
			find_package(OpenImageIO CONFIG REQUIRED)
		elseif(v3d_package STREQUAL "pxr")
			# moya's packages above find OpenUSD when moya is built, and it is not searched twice.
			if(NOT pxr_FOUND)
				find_package(pxr CONFIG REQUIRED)
			endif()
		elseif(v3d_package MATCHES "^(CDT|glm|EnTT|spdlog|NanoSVG|harfbuzz)$")
			find_package(${v3d_package} CONFIG REQUIRED)
		else()
			find_package(${v3d_package} REQUIRED)
		endif()
	endforeach()
endmacro()
