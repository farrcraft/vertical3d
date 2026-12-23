v3d_add_api_library(material_materialx
	"Definition.h" "Definition.cxx"
	"Definitions.h" "Definitions.cxx"
	"Document.h" "Document.cxx"
	"Libraries.h" "Libraries.cxx"
	"Port.h"
	"Translate.h" "Translate.cxx"
	"internal/Folder.h" "internal/Folder.cxx"
	"internal/Reader.h" "internal/Reader.cxx"
	"internal/Translation.h"
	"internal/TranslationGraphs.h" "internal/TranslationGraphs.cxx"
	"internal/Values.h" "internal/Values.cxx"
	"internal/Writer.h" "internal/Writer.cxx")

# PUBLIC: the documents hold material::Material values and say why they failed by a
# type::Failure. Every header names MaterialX's document and node types, and Libraries.h the
# directory it reads as a Boost.Filesystem path.
target_link_libraries(v3dlib_material_materialx PUBLIC v3dlib_material v3dlib_type MaterialXCore Boost::filesystem)

# PRIVATE: MaterialX's XML reads the libraries and reads and writes documents. glm, for the values
# of constants and the placement of textures.
target_link_libraries(v3dlib_material_materialx PRIVATE MaterialXFormat glm::glm)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
