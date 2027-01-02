v3d_add_api_library(interchange
	"Camera.h"
	"Channel.h" "Channel.cxx"
	"clip/Clip.h" "clip/Clip.cxx"
	"constraint/Channels.h" "constraint/Channels.cxx"
	"constraint/Constraints.h"
	"constraint/Keys.h" "constraint/Keys.cxx"
	"constraint/Rescale.h" "constraint/Rescale.cxx"
	"constraint/Skeleton.h" "constraint/Skeleton.cxx"
	"Curves.h"
	"Image.h" "Image.cxx"
	"Imported.h"
	"Light.h"
	"MaterialTools.h"
	"Mesh.h"
	"mesh/Attribute.h"
	"mesh/Crease.h"
	"mesh/Influence.h" "mesh/Influence.cxx"
	"mesh/PointCrease.h"
	"mesh/PointKey.h"
	"mesh/Slot.h" "mesh/Slot.cxx"
	"mesh/Target.h" "mesh/Target.cxx"
	"figure/Figure.h"
	"figure/Look.h"
	"figure/Part.h"
	"figure/Rescale.h" "figure/Rescale.cxx"
	"internal/Lengths.h" "internal/Lengths.cxx"
	"internal/Span.h" "internal/Span.cxx"
	"Node.h"
	"Opacity.h" "Opacity.cxx"
	"Scene.h"
	"Placement.h" "Placement.cxx"
	"Rescale.h" "Rescale.cxx"
	"skin/Skin.h" "skin/Skin.cxx"
	"skin/Wearers.h" "skin/Wearers.cxx"
	"WeightKeys.h" "WeightKeys.cxx"
	"GltfFile.h" "GltfFile.cxx"
	"CgltfImpl.cxx")

# PUBLIC: a scene places each node by a type::Transform and holds curve::Curve,
# material::Material, animation::rig::Rig and animation::constraint::Solver values.
# glm, for the points and values.
# MaterialTools.h names a directory as a Boost.Filesystem path.
target_link_libraries(v3dlib_interchange PUBLIC v3dlib_animation v3dlib_curve v3dlib_material v3dlib_type Boost::filesystem glm::glm)

# PRIVATE: GltfFile reads a document and its buffers through asset::readFile.
target_link_libraries(v3dlib_interchange PRIVATE v3dlib_asset)

# PRIVATE: no header here includes cgltf's. GltfFile.h declares cgltf_data without it. The
# implementation is compiled here, once for every program. interchange_gltf, interchange_rig and
# asset_media's loaders include the header themselves to read the files GltfFile opens.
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
