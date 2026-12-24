v3d_add_api_library(asset_media
	"Loaders.h" "Loaders.cpp"
	"SpriteRegion.h" "SpriteRegion.cpp"
	"SpriteSheet.h" "SpriteSheet.cpp"
	"SpriteSheets.h" "SpriteSheets.cpp"
	"kind/Image.h" "kind/Image.cpp"
	"kind/Model.h" "kind/Model.cpp"
	"kind/Rig.h" "kind/Rig.cpp"
	"loader/Gltf.h" "loader/Gltf.cpp"
	"loader/GltfRig.h" "loader/GltfRig.cpp"
	"loader/Image.h" "loader/Image.cpp"
	"internal/Attributes.h"
	"internal/Bucket.h"
	"internal/Dropped.h"
	"internal/Embedded.h" "internal/Embedded.cpp"
	"internal/EventFields.h" "internal/EventFields.cpp"
	"internal/GltfData.h" "internal/GltfData.cpp"
	"internal/Placed.h"
	"internal/Rig.h"
	"internal/RigAnimation.h" "internal/RigAnimation.cpp"
	"internal/RigFields.h" "internal/RigFields.cpp"
	"internal/RigFile.h"
	"internal/RigNodes.h"
	"internal/RigReader.h" "internal/RigReader.cpp"
	"internal/Sampled.h" "internal/Sampled.cpp"
	"internal/Span.h"
	"internal/attachment/Skinning.h" "internal/attachment/Skinning.cpp"
	"internal/constraint/Fields.h" "internal/constraint/Fields.cpp"
	"internal/constraint/Joints.h" "internal/constraint/Joints.cpp"
	"internal/constraint/Keying.h" "internal/constraint/Keying.cpp"
	"internal/constraint/Kind.h" "internal/constraint/Kind.cpp"
	"internal/constraint/Listed.h"
	"internal/constraint/RigConstraints.h" "internal/constraint/RigConstraints.cpp"
	"internal/constraint/SkeletonConstraints.h" "internal/constraint/SkeletonConstraints.cpp"
	"internal/constraint/Words.h" "internal/constraint/Words.cpp")

# PUBLIC: the kinds derive from asset::Asset and the loaders from asset::Loader, and each kind
# names the payload it carries - an image::Image, a model::Model, or an animation::rig::Rig and
# its clips. glm, because SpriteSheet.h hands out a region as a uv pair.
target_link_libraries(v3dlib_asset_media PUBLIC v3dlib_log v3dlib_asset v3dlib_image v3dlib_model v3dlib_animation glm::glm)

# PRIVATE: the readers return a type::Failure, and the rig loader reads the JSON of the
# extensions cgltf keeps as text.
target_link_libraries(v3dlib_asset_media PRIVATE v3dlib_type Boost::json)

# PRIVATE: only the gltf loader includes the header. No public header here names a cgltf type.
# The internal/ headers do, and only this library's own sources include them. The loader opens
# its files through interchange::GltfFile, which also holds cgltf's implementation, compiled
# once for every program.
target_include_directories(v3dlib_asset_media PRIVATE "${V3D_CGLTF_INCLUDE_DIR}")
target_link_libraries(v3dlib_asset_media PRIVATE v3dlib_interchange)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
