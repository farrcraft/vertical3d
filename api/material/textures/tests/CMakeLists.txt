# The presets, the sets they find and read, and the sets they write. Each case makes its images in a
# directory of its own.
v3d_add_test(material_textures
	"TestMain.cxx"
	"Folder.h"
	"ComposeTest.cxx"
	"FindTest.cxx"
	"PresetTest.cxx"
	"WriteTest.cxx")

target_link_libraries(v3dtest_material_textures PRIVATE v3dlib_material_textures v3dlib_asset v3dlib_colour v3dlib_image v3dlib_image_production
	v3dlib_material v3dlib_type Boost::filesystem Boost::json glm::glm)
