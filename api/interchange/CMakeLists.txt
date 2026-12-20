v3d_add_api_library(interchange
	"Attribute.h"
	"Camera.h"
	"Channel.h" "Channel.cxx"
	"Crease.h"
	"Curves.h"
	"Imported.h"
	"Light.h"
	"Mesh.h"
	"Node.h"
	"PointCrease.h"
	"Scene.h"
	"Placement.h" "Placement.cxx"
	"Rescale.h" "Rescale.cxx"
	"Gltf.h" "Gltf.cxx"
	"GltfFile.h" "GltfFile.cxx"
	"CgltfImpl.cxx"
	"internal/Reader.h" "internal/Reader.cxx"
	"internal/Writer.h" "internal/Writer.cxx")

# PUBLIC: a scene places each node by a type::Transform and holds curve::Curve values. glm, for
# the points and values.
target_link_libraries(v3dlib_interchange PUBLIC v3dlib_curve v3dlib_type glm::glm)

# PRIVATE: GltfFile reads a document and its buffers through asset::readFile, and the glTF
# writer writes its files through asset::writeFile.
target_link_libraries(v3dlib_interchange PRIVATE v3dlib_asset)

# PRIVATE: the glTF writer cuts each face into triangles through brep::triangulatePolygon.
target_link_libraries(v3dlib_interchange PRIVATE v3dlib_brep)

# PRIVATE: the glTF reader parses the JSON text cgltf keeps for an extension it has no struct
# for, and the glTF writer builds its document as JSON.
target_link_libraries(v3dlib_interchange PRIVATE Boost::json)

# PRIVATE: no header here includes cgltf's. GltfFile.h declares cgltf_data without it, and
# internal/Reader.h, which includes it, is included only by this library's own sources. The
# implementation is compiled here, once for every program. asset_media's model loader opens its
# files through GltfFile, and includes the header itself to read them.
target_include_directories(v3dlib_interchange PRIVATE "${V3D_CGLTF_INCLUDE_DIR}")

# cgltf is a third party header compiled here rather than vendored into the tree. Its
# implementation half is not held to /W4 or to either analyser, because a local fix would be
# lost the next time the port updates. The pragma in the file drops the warning level,
# /analyze- takes it out of MSVC's analysis and SKIP_LINTING out of clang-tidy's.
set_source_files_properties("CgltfImpl.cxx" PROPERTIES SKIP_LINTING TRUE)
if(MSVC)
	set_source_files_properties("CgltfImpl.cxx" PROPERTIES COMPILE_OPTIONS "/analyze-")
else()
	# -w is what the pragma does for MSVC, which Clang and GCC take from the command line
	set_source_files_properties("CgltfImpl.cxx" PROPERTIES COMPILE_OPTIONS "-w")
endif()

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
