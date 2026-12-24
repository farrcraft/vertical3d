v3d_add_api_library(material
	"Attribute.h"
	"Composition.h"
	"Constant.h" "Constant.cxx"
	"Id.h" "Id.cxx"
	"Input.h" "Input.cxx"
	"Material.h" "Material.cxx"
	"Node.h"
	"OpenPbr.h" "OpenPbr.cxx"
	"Output.h"
	"Shader.h"
	"Texture.h"
	"Type.h" "Type.cxx")

# PUBLIC: glm, for the values of constants and the placement of textures.
target_link_libraries(v3dlib_material PUBLIC glm::glm)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
