v3d_add_api_library(material_textures
	"Compose.h" "Compose.cxx"
	"Destination.h"
	"Found.h"
	"Find.h" "Find.cxx"
	"Preset.h" "Preset.cxx"
	"Presets.h" "Presets.cxx"
	"Set.h" "Set.cxx"
	"Write.h" "Write.cxx"
	"Written.h"
	"internal/Colours.h" "internal/Colours.cxx"
	"internal/Grouping.h" "internal/Grouping.cxx"
	"internal/Names.h" "internal/Names.cxx"
	"internal/Pixels.h" "internal/Pixels.cxx"
	"internal/Reader.h" "internal/Reader.cxx"
	"internal/Writer.h" "internal/Writer.cxx")

# The default presets, in the order a set is matched against them. Each is compiled in, so a program
# reads sets with no file beside it.
set(V3D_TEXTURE_PRESETS "")
foreach(preset IN ITEMS painter-metal-rough painter-openpbr gltf generic)
	set(source "${CMAKE_CURRENT_SOURCE_DIR}/presets/${preset}.json")
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
	file(READ "${source}" document)
	string(APPEND V3D_TEXTURE_PRESETS "    std::string_view(R\"preset(${document})preset\"),\n")
endforeach()
configure_file("Defaults.inc.in" "${CMAKE_CURRENT_BINARY_DIR}/presets/Defaults.inc" @ONLY)
target_include_directories(v3dlib_material_textures PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

# PUBLIC: a set holds material::Input values, a call says why it failed by a type::Failure and takes
# a colour::Config, a preset is written as a boost::json document, and files are Boost.Filesystem
# paths.
target_link_libraries(v3dlib_material_textures PUBLIC v3dlib_material v3dlib_type v3dlib_colour Boost::filesystem Boost::json)

# PRIVATE: presets are read as checked JSON and files are written through asset, and a set's images
# are read and written through the production image library. glm, for halves and colours.
target_link_libraries(v3dlib_material_textures PRIVATE v3dlib_asset v3dlib_image v3dlib_image_production glm::glm)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
