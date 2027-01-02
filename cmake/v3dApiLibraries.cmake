# What each api library depends on. This is the only place in the tree that states it before
# any library has been configured.
#
# A consumer names the libraries it links in V3D_LIBRARIES, and gets those and every library
# they depend on. Nothing else is added and no package outside that set is looked for, so an
# app that uses only v3d::image does not need the Vulkan SDK to configure.
#
# This repeats what each library's own target_link_libraries already says.
# v3d_api_verify_manifest below keeps the two in step: it reads the real link graph once every
# library has been added, and fails the configure on a difference in either direction.

# Every api library, by the name that follows v3dlib_ and v3d::.
set(V3D_API_LIBRARIES
	animation asset asset_media audio brep colour curve database ecs engine event font grid image
	image_production input interchange interchange_gltf interchange_rig interchange_usd log material material_materialx material_textures model render
	rib script shell type ui version window)

# PATH is the directory under api/ holding the library, which is the name except where a
# library sits under another one's directory. REQUIRES is the api libraries it links;
# PACKAGES is the third party packages it names.
#
# Boost is in no PACKAGES list: v3d_add_api_library links Boost::headers into every library,
# so there is no selection that does not need it and v3dDependencies.cmake resolves it
# unconditionally.

set(V3D_API_animation_PATH "animation")
set(V3D_API_animation_REQUIRES curve type)
set(V3D_API_animation_PACKAGES glm)

set(V3D_API_asset_PATH "asset")
set(V3D_API_asset_REQUIRES log type)
set(V3D_API_asset_PACKAGES)

# Under api/asset but a separate library: the loaders for formats that have to be decoded
# rather than read. A selection that only reads documents does not pull in their packages.
set(V3D_API_asset_media_PATH "asset/media")
set(V3D_API_asset_media_REQUIRES log animation asset image interchange interchange_rig model type)
set(V3D_API_asset_media_PACKAGES cgltf glm)

set(V3D_API_audio_PATH "audio")
set(V3D_API_audio_REQUIRES log event asset type)
set(V3D_API_audio_PACKAGES SDL3_mixer EnTT glm)

# CDT cuts a flat mesh into triangles between fixed edges. No public header includes it.
set(V3D_API_brep_PATH "brep")
set(V3D_API_brep_REQUIRES type)
set(V3D_API_brep_PACKAGES CDT glm)

# Colour spaces, by OpenColorIO, which comes from the manifest's moya feature. The one api library
# that links OpenColorIO, and no header includes it.
set(V3D_API_colour_PATH "colour")
set(V3D_API_colour_REQUIRES type)
set(V3D_API_colour_PACKAGES OpenColorIO glm)

set(V3D_API_curve_PATH "curve")
set(V3D_API_curve_REQUIRES type)
set(V3D_API_curve_PACKAGES glm)

# SQLite, for documents that are saved incrementally. No header includes it.
set(V3D_API_database_PATH "database")
set(V3D_API_database_REQUIRES)
set(V3D_API_database_PACKAGES unofficial-sqlite3)

set(V3D_API_ecs_PATH "ecs")
set(V3D_API_ecs_REQUIRES animation type)
set(V3D_API_ecs_PACKAGES glm EnTT)

set(V3D_API_engine_PATH "engine")
set(V3D_API_engine_REQUIRES log asset ecs event image input type version window)
set(V3D_API_engine_PACKAGES SDL3 EnTT glm)

# asset only for its checked JSON reads, which the bindings document is read through. A leaf
# library holding the reads would save event only Boost.Filesystem, which asset adds to log and
# type, and every app that dispatches events links it through engine.
set(V3D_API_event_PATH "event")
set(V3D_API_event_REQUIRES log asset type)
set(V3D_API_event_PACKAGES glm EnTT)

set(V3D_API_font_PATH "font")
set(V3D_API_font_REQUIRES log image type)
set(V3D_API_font_PACKAGES Freetype harfbuzz ICU glm thorvg)

set(V3D_API_grid_PATH "grid")
set(V3D_API_grid_REQUIRES type)
set(V3D_API_grid_PACKAGES glm)

set(V3D_API_image_PATH "image")
set(V3D_API_image_REQUIRES log type)
set(V3D_API_image_PACKAGES PNG JPEG NanoSVG glm)

# Under api/image but a separate library: the formats production tools exchange, read and written
# through OpenImageIO, which comes from the manifest's moya feature. The one api library that links
# OpenImageIO, and no header includes it. colour for the linear spaces an EXR file names, and zlib
# for the ZIP channels of a layered PSD.
set(V3D_API_image_production_PATH "image/production")
set(V3D_API_image_production_REQUIRES colour image type)
set(V3D_API_image_production_PACKAGES OpenImageIO ZLIB glm)

set(V3D_API_input_PATH "input")
set(V3D_API_input_REQUIRES event type)
set(V3D_API_input_PACKAGES SDL3 glm EnTT)

# A scene in no format's terms, and the glTF file a game's models are opened through. It owns
# cgltf's implementation. animation for the rigs a scene holds its cut-out figures as. asset only
# for readFile, which every file the api reads goes through, so that one function decides how a
# file is opened. A leaf library holding it would save interchange only log and Boost.Filesystem.
set(V3D_API_interchange_PATH "interchange")
set(V3D_API_interchange_REQUIRES animation asset curve material type)
set(V3D_API_interchange_PACKAGES cgltf glm)

# Under api/interchange but a separate library: scenes read from and written to glTF. It translates
# materials through MaterialX, which a game that opens a model does without. brep for the ear
# clipping that cuts a polygon into the triangles glTF holds.
set(V3D_API_interchange_gltf_PATH "interchange/gltf")
set(V3D_API_interchange_gltf_REQUIRES animation asset brep interchange interchange_rig material material_materialx type)
set(V3D_API_interchange_gltf_PACKAGES cgltf glm)

# Under api/interchange but a separate library: the engine's glTF extension, V3D_rig. The game's
# loaders and the scene reader both read it through this, so it links no MaterialX.
set(V3D_API_interchange_rig_PATH "interchange/rig")
set(V3D_API_interchange_rig_REQUIRES animation interchange type)
set(V3D_API_interchange_rig_PACKAGES cgltf glm)

# Under api/interchange but a separate library: the USD reader and writer, the one library that
# links OpenUSD. The package comes from the manifest's usd feature.
set(V3D_API_interchange_usd_PATH "interchange/usd")
set(V3D_API_interchange_usd_REQUIRES asset interchange curve material material_materialx type)
set(V3D_API_interchange_usd_PACKAGES glm pxr)

set(V3D_API_log_PATH "log")
set(V3D_API_log_REQUIRES)
set(V3D_API_log_PACKAGES spdlog)

# A material as plain data: OpenPBR's inputs, textures and patterns. It links no MaterialX, so a
# game reads a material without it.
set(V3D_API_material_PATH "material")
set(V3D_API_material_REQUIRES)
set(V3D_API_material_PACKAGES glm)

# Under api/material but a separate library: materials as MaterialX documents, checked against
# MaterialX's definitions, and other surfaces translated onto OpenPBR. The one api library that
# links MaterialX, which comes from the manifest's moya and usd features.
set(V3D_API_material_materialx_PATH "material/materialx")
set(V3D_API_material_materialx_REQUIRES material type)
set(V3D_API_material_materialx_PACKAGES MaterialX glm)

# Under api/material but a separate library: texture sets read into materials and written from them
# by presets. It reads and writes the images through image_production, so no game links it.
set(V3D_API_material_textures_PATH "material/textures")
set(V3D_API_material_textures_REQUIRES asset colour image image_production material type)
set(V3D_API_material_textures_PACKAGES glm)

set(V3D_API_model_PATH "model")
set(V3D_API_model_REQUIRES animation)
set(V3D_API_model_PACKAGES glm)

set(V3D_API_render_PATH "render")
set(V3D_API_render_REQUIRES log animation asset asset_media ecs image model type version window)
set(V3D_API_render_PACKAGES Vulkan VulkanMemoryAllocator SDL3 glm EnTT)

# RIB, which moya reads and the editor writes. It names neither Vulkan nor SDL.
set(V3D_API_rib_PATH "rib")
set(V3D_API_rib_REQUIRES log type)
set(V3D_API_rib_PACKAGES glm)

# TypeScript run on QuickJS. It names no window and no device.
set(V3D_API_script_PATH "script")
set(V3D_API_script_REQUIRES type)
set(V3D_API_script_PACKAGES qjs)

# What every app builds around its own code: the ui, the screen, the menu and the statistics
# overlay. It joins engine and ui, which do not depend on each other.
set(V3D_API_shell_PATH "shell")
set(V3D_API_shell_REQUIRES engine event ui asset render type window)
set(V3D_API_shell_PACKAGES EnTT)

# The tree's version, which every app shows and every library may read. It names nothing.
set(V3D_API_version_PATH "version")
set(V3D_API_version_REQUIRES)
set(V3D_API_version_PACKAGES)

set(V3D_API_type_PATH "type")
set(V3D_API_type_REQUIRES)
set(V3D_API_type_PACKAGES glm)

set(V3D_API_ui_PATH "ui")
set(V3D_API_ui_REQUIRES log render asset event font input type window)
set(V3D_API_ui_PACKAGES SDL3 glm EnTT)

# The OS window and its platform calls. It names no graphics API, so a selection that needs a
# window but no renderer does not need the Vulkan SDK.
set(V3D_API_window_PATH "window")
set(V3D_API_window_REQUIRES log type)
set(V3D_API_window_PACKAGES SDL3 glm)

# The imported target each package provides. The verification below recognises a package in
# a link line by this target. A package that provides only an include directory, such as cgltf,
# has no target and so cannot be checked this way.
set(V3D_PACKAGE_TARGETS
	"Vulkan::Vulkan=Vulkan"
	"GPUOpen::VulkanMemoryAllocator=VulkanMemoryAllocator"
	"SDL3::SDL3=SDL3"
	"SDL3_mixer::SDL3_mixer=SDL3_mixer"
	"Freetype::Freetype=Freetype"
	"harfbuzz::harfbuzz=harfbuzz"
	"thorvg::thorvg=thorvg"
	"ICU::uc=ICU"
	"ICU::data=ICU"
	"PNG::PNG=PNG"
	"JPEG::JPEG=JPEG"
	"NanoSVG::nanosvg=NanoSVG"
	"NanoSVG::nanosvgrast=NanoSVG"
	"CDT::CDT=CDT"
	"glm::glm=glm"
	"EnTT::EnTT=EnTT"
	"spdlog::spdlog=spdlog"
	"unofficial::sqlite3::sqlite3=unofficial-sqlite3"
	"qjs=qjs"
	"OpenColorIO::OpenColorIO=OpenColorIO"
	"OpenImageIO::OpenImageIO=OpenImageIO"
	"ZLIB::ZLIB=ZLIB"
	"MaterialXCore=MaterialX"
	"MaterialXFormat=MaterialX"
	"usd=pxr"
	"usdGeom=pxr"
	"usdLux=pxr")

# A package that provides only an include directory has no target to appear in a link line.
# The verification below cannot confirm the library still uses it, and accepts the manifest
# entry as it is.
set(V3D_PACKAGES_WITHOUT_TARGET cgltf)

# Expand V3D_LIBRARIES into the set of libraries to add and the set of packages to look for.
# Sets V3D_API_BUILD and V3D_API_PACKAGES in the caller's scope.
function(v3d_api_closure)
	set(pending ${V3D_LIBRARIES})
	set(closure)
	while(pending)
		list(POP_FRONT pending library)
		if(library IN_LIST closure)
			continue()
		endif()
		if(NOT library IN_LIST V3D_API_LIBRARIES)
			list(JOIN V3D_API_LIBRARIES " " known)
			message(FATAL_ERROR
				"V3D_LIBRARIES names '${library}', which is not an api library. "
				"The set is: ${known}")
		endif()
		list(APPEND closure ${library})
		list(APPEND pending ${V3D_API_${library}_REQUIRES})
	endwhile()

	set(packages)
	foreach(library IN LISTS closure)
		list(APPEND packages ${V3D_API_${library}_PACKAGES})
	endforeach()
	list(REMOVE_DUPLICATES packages)

	# alphabetical rather than in the order the closure was walked, so the configure output
	# and any diff of it are stable
	list(SORT closure)
	list(SORT packages)
	set(V3D_API_BUILD "${closure}" PARENT_SCOPE)
	set(V3D_API_PACKAGES "${packages}" PARENT_SCOPE)
endfunction()

# One manifest field of one library against what the link lines actually named. It appends to
# the list named by out_var, so it takes the variable's name, not its value.
function(v3d_api_compare library field actual out_var)
	set(declared ${V3D_API_${library}_${field}})
	set(problems ${${out_var}})
	foreach(entry IN LISTS actual)
		if(NOT entry IN_LIST declared)
			list(APPEND problems
				"  v3dlib_${library} links ${entry}, which V3D_API_${library}_${field} does not name")
		endif()
	endforeach()
	foreach(entry IN LISTS declared)
		if(entry IN_LIST V3D_PACKAGES_WITHOUT_TARGET)
			continue()
		endif()
		if(NOT entry IN_LIST actual)
			list(APPEND problems
				"  V3D_API_${library}_${field} names ${entry}, which v3dlib_${library} does not link")
		endif()
	endforeach()
	set(${out_var} "${problems}" PARENT_SCOPE)
endfunction()

# Read the link graph the libraries actually declared and compare it to the manifest above.
# Called once every api library has been added.
#
# A library missing from a REQUIRES list is the important failure. This tree always builds
# the whole api, so the omission would show only when a consumer selected a narrow set and got
# an unknown target. A manifest entry that no link line backs is reported too, because a stale
# entry adds a package to a configure that does not need it.
function(v3d_api_verify_manifest)
	set(problems)
	foreach(library IN LISTS V3D_API_BUILD)
		set(target "v3dlib_${library}")
		get_target_property(linked ${target} LINK_LIBRARIES)
		get_target_property(interface ${target} INTERFACE_LINK_LIBRARIES)
		set(named)
		foreach(list_ IN ITEMS linked interface)
			if(${list_})
				list(APPEND named ${${list_}})
			endif()
		endforeach()
		list(REMOVE_DUPLICATES named)

		# what the link lines say, in the manifest's vocabulary
		set(requires_)
		set(packages)
		foreach(entry IN LISTS named)
			if(entry MATCHES "^v3dlib_(.+)$")
				list(APPEND requires_ "${CMAKE_MATCH_1}")
			elseif(entry MATCHES "^Boost::")
				# resolved unconditionally, so no manifest entry claims it
			else()
				foreach(mapping IN LISTS V3D_PACKAGE_TARGETS)
					string(REPLACE "=" ";" mapping "${mapping}")
					list(GET mapping 0 imported)
					list(GET mapping 1 package)
					if(entry STREQUAL imported)
						list(APPEND packages "${package}")
					endif()
				endforeach()
			endif()
		endforeach()
		list(REMOVE_DUPLICATES requires_)
		list(REMOVE_DUPLICATES packages)

		v3d_api_compare("${library}" REQUIRES "${requires_}" problems)
		v3d_api_compare("${library}" PACKAGES "${packages}" problems)
	endforeach()

	if(problems)
		list(JOIN problems "\n" problems)
		message(FATAL_ERROR
			"The api manifest in cmake/v3dApiLibraries.cmake disagrees with the link "
			"graph:\n${problems}\n"
			"Update the manifest to match.")
	endif()
endfunction()

# Which api library owns a path under api/: the one whose PATH is the longest prefix of it, so
# interchange/usd/Usd.h is interchange_usd's and interchange/Scene.h is interchange's.
# Sets out_var to the library, or to nothing for a path no library owns.
function(v3d_api_owner relative out_var)
	set(owner)
	set(longest 0)
	foreach(library IN LISTS V3D_API_LIBRARIES)
		set(prefix "${V3D_API_${library}_PATH}/")
		string(LENGTH "${prefix}" length)
		string(FIND "${relative}" "${prefix}" at)
		if(at EQUAL 0 AND length GREATER longest)
			set(owner ${library})
			set(longest ${length})
		endif()
	endforeach()
	set(${out_var} "${owner}" PARENT_SCOPE)
endfunction()

# Read every library's headers and compare what they include from the rest of the api with
# what the library links PUBLIC. Called once every api library has been added, with the api/
# directory the libraries were added from.
#
# A library links another PUBLIC when one of its headers includes one of that library's
# headers, and PRIVATE otherwise. A wrong link still compiles as long as some other library
# happens to export the same dependency, so the compiler does not catch it. A header that
# includes what its library links PRIVATE fails here, and so does a PUBLIC link that no header
# needs.
#
# It runs at configure, so a header edited since then is checked at the next one. CI
# configures every run.
function(v3d_api_verify_visibility root)
	set(problems)
	foreach(library IN LISTS V3D_API_BUILD)
		get_target_property(interface "v3dlib_${library}" INTERFACE_LINK_LIBRARIES)
		# a PRIVATE link of a static library appears here as $<LINK_ONLY:...>, which the match
		# below leaves out
		set(public)
		if(interface)
			foreach(entry IN LISTS interface)
				if(entry MATCHES "^v3dlib_(.+)$")
					list(APPEND public "${CMAKE_MATCH_1}")
				endif()
			endforeach()
		endif()

		file(GLOB_RECURSE headers RELATIVE "${root}" "${root}/${V3D_API_${library}_PATH}/*.h")
		set(included)
		foreach(header IN LISTS headers)
			# a test's headers are not the library's, and nor are those of a library nested in
			# this one's directory. A header under internal/ is included only by the library's
			# own sources, so what it includes is linked PRIVATE.
			if(header MATCHES "/tests/" OR header MATCHES "/internal/")
				continue()
			endif()
			v3d_api_owner("${header}" owner)
			if(NOT owner STREQUAL library)
				continue()
			endif()
			file(STRINGS "${root}/${header}" lines REGEX "^#include <api/")
			foreach(line IN LISTS lines)
				if(NOT line MATCHES "^#include <api/([^>]+)>")
					continue()
				endif()
				set(target_header "${CMAKE_MATCH_1}")
				v3d_api_owner("${target_header}" dependency)
				if(NOT dependency OR dependency STREQUAL library)
					continue()
				endif()
				list(APPEND included ${dependency})
				if(NOT dependency IN_LIST public)
					list(APPEND problems
						"  ${header} includes api/${target_header}, and v3dlib_${library} does not link v3dlib_${dependency} PUBLIC")
				endif()
			endforeach()
		endforeach()

		foreach(dependency IN LISTS public)
			if(NOT dependency IN_LIST included)
				list(APPEND problems
					"  v3dlib_${library} links v3dlib_${dependency} PUBLIC, and none of its headers includes that library")
			endif()
		endforeach()
	endforeach()

	if(problems)
		list(JOIN problems "\n" problems)
		message(FATAL_ERROR
			"An api library's link visibility disagrees with its headers:\n${problems}\n"
			"Link PUBLIC what a header includes and PRIVATE what only a source does - "
			"docs/contributing/Build.md#linking-rules.")
	endif()
endfunction()
