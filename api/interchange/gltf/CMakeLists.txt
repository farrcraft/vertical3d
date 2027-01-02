v3d_add_api_library(interchange_gltf
	"Gltf.h" "Gltf.cxx"
	"internal/AnimationReader.h" "internal/AnimationReader.cxx"
	"internal/AnimationWriter.h" "internal/AnimationWriter.cxx"
	"internal/ConstraintReader.h" "internal/ConstraintReader.cxx"
	"internal/Figures.h" "internal/Figures.cxx"
	"internal/Images.h" "internal/Images.cxx"
	"internal/Look.h" "internal/Look.cxx"
	"internal/Looks.h" "internal/Looks.cxx"
	"internal/Marks.h" "internal/Marks.cxx"
	"internal/Materials.h" "internal/Materials.cxx"
	"internal/Reader.h" "internal/Reader.cxx"
	"internal/SkinReader.h" "internal/SkinReader.cxx"
	"internal/SkinWriter.h" "internal/SkinWriter.cxx"
	"internal/Tangents.h" "internal/Tangents.cxx"
	"internal/Uri.h" "internal/Uri.cxx"
	"internal/Writer.h" "internal/Writer.cxx")

# PUBLIC: the reader returns an interchange::Scene, the writer takes one, and the writer says why
# it failed by a type::Failure. Gltf.h names MaterialX's directory as a Boost.Filesystem path.
target_link_libraries(v3dlib_interchange_gltf PUBLIC v3dlib_interchange v3dlib_type Boost::filesystem)

# PRIVATE: the reader and the writer translate materials onto OpenPBR through material_materialx,
# whose headers no header here includes. The writer writes its files through asset::writeFile and
# cuts each face into triangles through brep::triangulatePolygon. glm, for the points and values.
target_link_libraries(v3dlib_interchange_gltf PRIVATE v3dlib_material v3dlib_material_materialx v3dlib_asset v3dlib_brep glm::glm)

# PRIVATE: the reader parses the JSON text cgltf keeps for an extension it has no struct for, and
# the writer builds its document as JSON.
target_link_libraries(v3dlib_interchange_gltf PRIVATE Boost::json)

# PRIVATE: the reader reads a file's cut-out figures and its constraints through interchange_rig, as
# a game does. The writer writes them, its buffer and its skins through it.
target_link_libraries(v3dlib_interchange_gltf PRIVATE v3dlib_animation v3dlib_interchange_rig)

# PRIVATE: the readers' internal headers include cgltf's, and only this library's own sources
# include them. interchange compiles the implementation.
target_include_directories(v3dlib_interchange_gltf PRIVATE "${V3D_CGLTF_INCLUDE_DIR}")

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
