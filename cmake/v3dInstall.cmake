# The install tree a release ships. On Windows it is one flat directory: every app, the DLLs they
# load, the MSVC runtime, data/ with each app's own assets in data/<executable>/, OpenUSD's
# plugins in usd/, MaterialX's standard libraries in materialx/, and NOTICES.txt. The engine
# finds data/ beside the executable, and the editor finds moya beside itself, so an app runs from
# the install as it does from the build.
#
# Elsewhere, as in the Flatpak, the same flat directory is lib/vertical3d under the prefix, and
# bin/ holds a link to each app. The libraries the apps load are the system's, or the Flatpak's.
#
# On macOS each windowed app is an app bundle at the root of the prefix. The programs of a bundle
# are in Contents/MacOS, the libraries they load in Contents/Frameworks, and every other file in
# Contents/Resources, with data/ laid out as on Windows. The bundle carries Vulkan's loader and
# the driver KosmicKrisp. moya, imagetool and the headless editor are in the editor's bundle. moya
# looks beside itself for what it loads, so a link in Contents/MacOS leads to each thing of its
# that is in Contents/Resources.
#
# Each app adds itself with v3d_install_app, and the root calls v3d_install_release once after
# every app has, then v3d_package_release.

include(GNUInstallDirs)

# The directory the apps are installed in, relative to the prefix, and the one that holds the files
# moya reads. On macOS these are the editor's bundle's, which moya is in, and each other bundle's
# are named where it is installed.
if(WIN32)
	set(V3D_INSTALL_APP_DIR ".")
elseif(APPLE)
	set(V3D_INSTALL_APP_DIR "Vertical3D Editor.app/Contents/MacOS")
else()
	set(V3D_INSTALL_APP_DIR "${CMAKE_INSTALL_LIBDIR}/vertical3d")
endif()
if(APPLE)
	set(V3D_INSTALL_RESOURCE_DIR "Vertical3D Editor.app/Contents/Resources")
	# KosmicKrisp's library. scripts/portable/driver.sh fetches the build of it a release carries
	set(V3D_VULKAN_DRIVER "" CACHE FILEPATH "KosmicKrisp's library, which each app bundle carries a copy of, or empty to install no bundle")
else()
	set(V3D_INSTALL_RESOURCE_DIR "${V3D_INSTALL_APP_DIR}")
endif()

# The version a release shows, as the apps' version resources and the installer name it. It is
# set when the tree is configured, so a build that is not a release shows the number marked as a
# development build, without the commit the apps' own text names.
function(v3d_release_version out)
	if(NOT V3D_RELEASE)
		set(${out} "${vertical3d_VERSION}-dev" PARENT_SCOPE)
	elseif(V3D_PRERELEASE STREQUAL "")
		set(${out} "${vertical3d_VERSION}" PARENT_SCOPE)
	else()
		set(${out} "${vertical3d_VERSION}-${V3D_PRERELEASE}" PARENT_SCOPE)
	endif()
endfunction()

# Install an app's executable into the apps' directory. On Windows, give it a version resource,
# which Windows shows in the file's properties. v3d_install_release installs the DLLs it loads,
# once for every app, and the installer gives each windowed app a Start menu entry. On macOS,
# v3d_install_release installs it in its bundle. Elsewhere, put a link to it in bin/.
#
# @param target the app's executable
# @param name what the app is called, in its Start menu entry, its version resource and the name of
#        its bundle
function(v3d_install_app target name)
	set_property(GLOBAL APPEND PROPERTY V3D_INSTALLED_APPS "${target}")
	set_property(GLOBAL PROPERTY V3D_APP_NAME_${target} "${name}")
	if(APPLE)
		return()
	endif()
	install(TARGETS ${target} RUNTIME DESTINATION "${V3D_INSTALL_APP_DIR}")
	if(NOT WIN32)
		# the link is relative, so the tree can be installed under any prefix
		install(CODE "
			set(bin \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${CMAKE_INSTALL_BINDIR}\")
			file(MAKE_DIRECTORY \"\${bin}\")
			file(CREATE_LINK \"../${V3D_INSTALL_APP_DIR}/$<TARGET_FILE_NAME:${target}>\"
				\"\${bin}/$<TARGET_FILE_NAME:${target}>\" SYMBOLIC)")
		return()
	endif()

	v3d_release_version(version)
	set(numbers "${vertical3d_VERSION_MAJOR},${vertical3d_VERSION_MINOR},${vertical3d_VERSION_PATCH},0")
	set(script "${CMAKE_CURRENT_BINARY_DIR}/${target}_version.rc")
	file(GENERATE OUTPUT "${script}" CONTENT "1 VERSIONINFO
FILEVERSION ${numbers}
PRODUCTVERSION ${numbers}
FILEOS 0x40004
FILETYPE 0x1
BEGIN
    BLOCK \"StringFileInfo\"
    BEGIN
        BLOCK \"040904B0\"
        BEGIN
            VALUE \"CompanyName\", \"Vertical3D\"
            VALUE \"FileDescription\", \"${name}\"
            VALUE \"FileVersion\", \"${version}\"
            VALUE \"InternalName\", \"${target}\"
            VALUE \"LegalCopyright\", \"Copyright (c) Joshua Farr, under the MIT License\"
            VALUE \"OriginalFilename\", \"$<TARGET_FILE_NAME:${target}>\"
            VALUE \"ProductName\", \"Vertical3D\"
            VALUE \"ProductVersion\", \"${version}\"
        END
    END
    BLOCK \"VarFileInfo\"
    BEGIN
        VALUE \"Translation\", 0x409, 1200
    END
END
")
	target_sources(${target} PRIVATE "${script}")
endfunction()

# Install a file or a directory that moya reads from beside itself. It is in the apps' directory,
# but on macOS a bundle keeps only code there, so the bundle's resources hold it and a link beside
# moya leads to it.
#
# @param kind DIRECTORY or FILE
# @param name the path moya reads it at, relative to its own directory
# @param source the file, or the directory whose contents are installed under that name
# @param ARGN for a directory, further arguments of install(DIRECTORY)
function(v3d_install_beside_moya kind name source)
	get_filename_component(directory "${name}" DIRECTORY)
	if(kind STREQUAL "DIRECTORY")
		install(DIRECTORY "${source}/" DESTINATION "${V3D_INSTALL_RESOURCE_DIR}/${name}" ${ARGN})
	else()
		install(FILES "${source}" DESTINATION "${V3D_INSTALL_RESOURCE_DIR}/${directory}")
	endif()
	if(APPLE)
		set(link "${V3D_INSTALL_APP_DIR}/${name}")
		get_filename_component(holder "${link}" DIRECTORY)
		file(RELATIVE_PATH to "/${holder}" "/${V3D_INSTALL_RESOURCE_DIR}/${name}")
		install(CODE "
			file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${holder}\")
			file(CREATE_LINK \"${to}\" \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${link}\" SYMBOLIC)")
	endif()
endfunction()

# Write the notices of what an install holds, from its packages, as the tree is installed. A build
# may take the packages of moya's HIP back end from a vcpkg install of their own, which holds their
# notices.
#
# @param tree the directory the notices are for, relative to the prefix, or empty for all of it
# @param out the file to write, relative to the prefix
function(v3d_install_notices tree out)
	set(roots "${VCPKG_INSTALLED_DIR}")
	if(V3D_MOYA_HIP)
		foreach(directory IN ITEMS "${hiprt_DIR}" "${OpenImageDenoise_DIR}")
			# a package's configuration is in <root>/<triplet>/share/<package>
			get_filename_component(root "${directory}/../../.." ABSOLUTE)
			if(EXISTS "${root}/vcpkg/status")
				list(APPEND roots "${root}")
			endif()
		endforeach()
		list(REMOVE_DUPLICATES roots)
	endif()
	set(packages "")
	foreach(root IN LISTS roots)
		string(APPEND packages " --installed \"${root}\"")
	endforeach()
	if(tree)
		string(PREPEND tree "/")
	endif()
	find_program(V3D_NODE node)
	if(NOT V3D_NODE)
		install(CODE "message(FATAL_ERROR \"installing writes NOTICES.txt with node, which is not on the PATH\")")
		return()
	endif()
	install(CODE "
		execute_process(COMMAND \"${V3D_NODE}\" \"${V3D_ROOT}/scripts/notices.ts\"
			${packages} --tree \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}${tree}\"
			--out \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/${out}\"
			RESULT_VARIABLE failed)
		if(failed STREQUAL \"1\")
			message(FATAL_ERROR \"scripts/notices.ts found something without a licence, and wrote no NOTICES.txt\")
		elseif(failed)
			message(FATAL_ERROR \"scripts/notices.ts could not run with ${V3D_NODE} (\${failed}), and wrote no NOTICES.txt\")
		endif()")
endfunction()

# Install one app bundle: its programs with the data each reads, the shared data, the libraries
# they load, Vulkan's loader and its driver, the icon, the Info.plist and the notices.
#
# @param app the windowed app the bundle opens
# @param programs every program in it, the app among them
# @param modules the modules the programs load while running, whose libraries the bundle carries too
function(v3d_install_bundle app programs modules)
	get_property(V3D_BUNDLE_NAME GLOBAL PROPERTY V3D_APP_NAME_${app})
	set(contents "${V3D_BUNDLE_NAME}.app/Contents")
	set(scanned "")
	foreach(program IN LISTS programs)
		set_target_properties(${program} PROPERTIES INSTALL_RPATH "@executable_path/../Frameworks")
		install(TARGETS ${program} RUNTIME DESTINATION "${contents}/MacOS")
		string(APPEND scanned "$<TARGET_FILE:${program}>;")
		get_target_property(data ${program} V3D_APP_DATA)
		if(data)
			install(DIRECTORY "${data}/" DESTINATION "${contents}/Resources/data/$<TARGET_FILE_BASE_NAME:${program}>")
		endif()
	endforeach()
	install(DIRECTORY "${V3D_ROOT}/data/" DESTINATION "${contents}/Resources/data")

	# The libraries are found from the programs and modules of the build, whose run paths name
	# vcpkg's directory. The installed ones name the bundle's
	set(loaded "")
	foreach(module IN LISTS modules)
		string(APPEND loaded "$<TARGET_FILE:${module}>;")
	endforeach()
	set(installed "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
	install(CODE "
		set(V3D_BUNDLE_CONTENTS \"${contents}\")
		set(V3D_BUNDLE_PROGRAMS \"${scanned}\")
		set(V3D_BUNDLE_MODULES \"${loaded}\")
		set(V3D_BUNDLE_DRIVER \"${V3D_VULKAN_DRIVER}\")
		set(V3D_LIBRARY_DIRECTORY \"$<IF:$<CONFIG:Debug>,${installed}/debug/lib,${installed}/lib>\")")
	install(SCRIPT "${V3D_ROOT}/cmake/v3dInstallBundle.cmake")

	# The icon is drawn as on Windows, and scripts/icns.ts puts its largest image in the format of
	# macOS's icons
	get_target_property(icon ${app} V3D_APP_ICON)
	find_program(V3D_NODE node)
	if(V3D_NODE)
		set(drawn "${CMAKE_BINARY_DIR}/bundles/${app}")
		add_custom_command(OUTPUT "${drawn}.icns"
			COMMAND appicon "${icon}" "${drawn}.ico"
			COMMAND "${V3D_NODE}" "${V3D_ROOT}/scripts/icns.ts" "${drawn}.ico" "${drawn}.icns"
			DEPENDS appicon "${icon}" "${V3D_ROOT}/scripts/icns.ts"
			COMMENT "Drawing ${app}'s icon"
			VERBATIM)
		add_custom_target(${app}_icns ALL DEPENDS "${drawn}.icns")
		install(FILES "${drawn}.icns" DESTINATION "${contents}/Resources")
	endif()

	# What the Info.plist says of the app. The editor's identifier is the Flatpak's, and each
	# demo's is a part of it, as its desktop entry's name there is
	set(V3D_BUNDLE_EXECUTABLE "${app}")
	set(V3D_BUNDLE_IDENTIFIER "com.farrcraft.Vertical3D")
	set(V3D_BUNDLE_CATEGORY "public.app-category.graphics-design")
	if(NOT app STREQUAL "vertical3d")
		string(APPEND V3D_BUNDLE_IDENTIFIER ".${V3D_BUNDLE_NAME}")
		set(V3D_BUNDLE_CATEGORY "public.app-category.games")
	endif()
	v3d_release_version(V3D_BUNDLE_VERSION)
	configure_file("${V3D_ROOT}/cmake/Info.plist.in" "${CMAKE_BINARY_DIR}/bundles/${app}.plist" @ONLY)
	install(FILES "${CMAKE_BINARY_DIR}/bundles/${app}.plist" DESTINATION "${contents}" RENAME "Info.plist")
	v3d_install_notices("${V3D_BUNDLE_NAME}.app" "${contents}/Resources/NOTICES.txt")
endfunction()

# Install every app in its bundle: a bundle for each windowed app, with the others in the editor's.
function(v3d_install_bundles)
	get_property(apps GLOBAL PROPERTY V3D_INSTALLED_APPS)
	set(windowed "")
	set(console "")
	foreach(app IN LISTS apps)
		get_target_property(windows ${app} WIN32_EXECUTABLE)
		if(windows)
			list(APPEND windowed "${app}")
		else()
			list(APPEND console "${app}")
		endif()
	endforeach()

	# what moya and the editor load while running
	set(modules hdMoya)
	get_property(isas GLOBAL PROPERTY V3D_MOYA_CPU_ISAS)
	foreach(isa IN LISTS isas)
		list(APPEND modules "moya_cpu_${isa}")
	endforeach()
	if(V3D_MOYA_OSL)
		list(APPEND modules moya_osl)
	endif()

	foreach(app IN LISTS windowed)
		if(app STREQUAL "vertical3d")
			v3d_install_bundle(${app} "${app};${console}" "${modules}")
		else()
			v3d_install_bundle(${app} "${app}" "")
		endif()
	endforeach()
endfunction()

# Install what every app shares: the shared data, the DLLs the apps load, the MSVC runtime and
# the notices. On macOS each bundle holds its own copy of what its programs load.
function(v3d_install_release)
	if(APPLE)
		v3d_install_bundles()
		return()
	endif()
	install(DIRECTORY "${V3D_ROOT}/data/" DESTINATION "${V3D_INSTALL_APP_DIR}/data")
	if(NOT WIN32)
		return()
	endif()

	# The DLLs come from vcpkg's install, found from the installed apps. The root's rules run
	# after every subdirectory's, so the apps are in place by then. An install over an earlier one
	# replaces its files, and leaves those the new one does not hold.
	set(installed "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
	install(CODE "set(V3D_DLL_DIRECTORY \"$<IF:$<CONFIG:Debug>,${installed}/debug/bin,${installed}/bin>\")")
	install(CODE "set(V3D_SCAN_DIRECTORY \"${CMAKE_BINARY_DIR}/install-scan\")")
	install(SCRIPT "${V3D_ROOT}/cmake/v3dInstallDependencies.cmake")

	# The MSVC runtime, beside the apps, so a machine without the redistributable runs them
	set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION .)
	include(InstallRequiredSystemLibraries)

	v3d_install_notices("" "NOTICES.txt")
endfunction()

# Install OpenUSD's plugins beside its DLLs, where OpenUSD looks for them, as
# v3d_copy_usd_plugins copies them into the build. Every app that reads USD calls it, and the
# plugins are installed once. v3d_install_release installs every library of OpenUSD's that the
# plugins name, and on macOS the plugins as well.
function(v3d_install_usd_plugins)
	get_property(installed GLOBAL PROPERTY V3D_USD_PLUGINS_INSTALLED)
	if(WIN32 AND NOT installed)
		install(DIRECTORY "$<TARGET_FILE_DIR:usd>/usd" DESTINATION .)
		set_property(GLOBAL PROPERTY V3D_USD_PLUGINS_INSTALLED ON)
	endif()
endfunction()

# Install OIDN's CPU device beside the apps, where OIDN's core loads it from while running. No app
# imports it. v3d_install_release installs OIDN's core and API, which moya, the editor and hdMoya
# import. A static OIDN is linked into each of them, and has no such module.
function(v3d_install_moya_denoiser)
	get_property(module GLOBAL PROPERTY V3D_MOYA_DENOISER_MODULE)
	if(module)
		install(FILES "${module}" DESTINATION "${V3D_INSTALL_APP_DIR}")
	endif()
endfunction()

# Install hdMoya, moya's Hydra render delegate, with its plugInfo.json into hdMoya/ in the apps'
# directory, where moya registers it with Plug as it does in the build. On Windows that is beside
# OpenUSD's libraries, and v3d_install_release installs the libraries the module loads. Elsewhere
# the module loads the prefix's libraries, or its bundle's on macOS.
function(v3d_install_moya_hydra)
	install(TARGETS hdMoya LIBRARY DESTINATION "${V3D_INSTALL_APP_DIR}/hdMoya")
	v3d_install_beside_moya(FILE "hdMoya/plugInfo.json" "$<TARGET_FILE_DIR:hdMoya>/plugInfo.json")
endfunction()

# The Windows installer, built by CPack's NSIS generator from the install rules: cpack in the
# build directory writes it. It installs the tree into Program Files, adds a Start menu entry for
# each windowed app, and an uninstaller. It registers no file types. A macro, because CPack reads
# its variables from the scope that includes it.
macro(v3d_package_release)
	if(WIN32)
		v3d_release_version(v3d_package_version)
		set(v3d_package_entries)
		get_property(v3d_package_apps GLOBAL PROPERTY V3D_INSTALLED_APPS)
		foreach(v3d_package_app IN LISTS v3d_package_apps)
			get_target_property(v3d_package_windowed ${v3d_package_app} WIN32_EXECUTABLE)
			if(v3d_package_windowed)
				get_property(v3d_package_name GLOBAL PROPERTY V3D_APP_NAME_${v3d_package_app})
				list(APPEND v3d_package_entries "${v3d_package_app}" "${v3d_package_name}")
			endif()
		endforeach()

		set(CPACK_GENERATOR NSIS)
		set(CPACK_PACKAGE_NAME "Vertical3D")
		set(CPACK_PACKAGE_VENDOR "Vertical3D")
		set(CPACK_PACKAGE_VERSION "${v3d_package_version}")
		set(CPACK_PACKAGE_INSTALL_DIRECTORY "Vertical3D")
		set(CPACK_PACKAGE_FILE_NAME "vertical3d-${v3d_package_version}-windows-x64-setup")
		set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/package")
		set(CPACK_PACKAGE_EXECUTABLES ${v3d_package_entries})
		set(CPACK_RESOURCE_FILE_LICENSE "${V3D_ROOT}/LICENSE")
		# The kernels of moya's HIP back end are nearly the same file for each GPU, so the installer
		# compresses every file as one stream, with a dictionary that reaches back over several of
		# them. An installer unpacks the stream in as much memory as the dictionary takes. CPack puts
		# its defines after SetCompressor, where the dictionary's size, in megabytes, has to be set.
		set(CPACK_NSIS_COMPRESSOR "/SOLID lzma")
		set(CPACK_NSIS_DEFINES "  SetCompressorDictSize 64")
		set(CPACK_NSIS_EXECUTABLES_DIRECTORY ".")
		set(CPACK_NSIS_INSTALLED_ICON_NAME "vertical3d.exe")
		set(CPACK_NSIS_DISPLAY_NAME "Vertical|3D ${v3d_package_version}")
		set(CPACK_NSIS_PACKAGE_NAME "Vertical|3D")
		set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
		include(CPack)
	endif()
endmacro()
