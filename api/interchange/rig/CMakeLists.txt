v3d_add_api_library(interchange_rig
	"Rigs.h" "Rigs.cxx"
	"Events.h" "Events.cxx"
	"Extension.h" "Extension.cxx"
	"Fields.h" "Fields.cxx"
	"constraint/Fields.h" "constraint/Fields.cxx"
	"constraint/Joints.h" "constraint/Joints.cxx"
	"constraint/Keying.h" "constraint/Keying.cxx"
	"constraint/Kind.h" "constraint/Kind.cxx"
	"constraint/Listed.h"
	"constraint/RigConstraints.h" "constraint/RigConstraints.cxx"
	"constraint/RigKinds.h" "constraint/RigKinds.cxx"
	"constraint/SkeletonConstraints.h" "constraint/SkeletonConstraints.cxx"
	"constraint/SkeletonKinds.h" "constraint/SkeletonKinds.cxx"
	"constraint/Words.h" "constraint/Words.cxx"
	"internal/Named.h" "internal/Named.cxx"
	"internal/RigAnimation.h" "internal/RigAnimation.cxx"
	"internal/RigFile.h"
	"internal/RigNodes.h"
	"internal/RigReader.h" "internal/RigReader.cxx"
	"internal/Sampled.h" "internal/Sampled.cxx"
	"internal/attachment/Extent.h" "internal/attachment/Extent.cxx"
	"internal/attachment/Skinning.h" "internal/attachment/Skinning.cxx"
	"write/Buffer.h" "write/Buffer.cxx"
	"write/Document.h" "write/Document.cxx"
	"write/Figures.h" "write/Figures.cxx"
	"write/SkeletonConstraints.h" "write/SkeletonConstraints.cxx"
	"write/Skin.h" "write/Skin.cxx"
	"write/Weighed.h" "write/Weighed.cxx"
	"write/internal/Animations.h" "write/internal/Animations.cxx"
	"write/internal/Attachments.h" "write/internal/Attachments.cxx"
	"write/internal/Bound.h" "write/internal/Bound.cxx"
	"write/internal/Clips.h" "write/internal/Clips.cxx"
	"write/internal/Constraints.h" "write/internal/Constraints.cxx"
	"write/internal/Extent.h" "write/internal/Extent.cxx"
	"write/internal/Paints.h" "write/internal/Paints.cxx"
	"write/internal/Part.h"
	"write/internal/Played.h"
	"write/internal/Above.h"
	"write/internal/Reading.h" "write/internal/Reading.cxx"
	"write/internal/Setup.h" "write/internal/Setup.cxx"
	"write/internal/Track.h"
	"write/internal/Turn.h"
	"write/internal/Turns.h" "write/internal/Turns.cxx"
	"write/internal/solver/Joints.h" "write/internal/solver/Joints.cxx"
	"write/internal/solver/Keyed.h" "write/internal/solver/Keyed.cxx"
	"write/internal/solver/Written.h")

# PUBLIC: Rigs.h hands out animation::rig::Rig and its clips, and the readers return a
# type::Failure. Extension.h hands out the JSON of an extension cgltf keeps as text.
target_link_libraries(v3dlib_interchange_rig PUBLIC v3dlib_animation v3dlib_type Boost::json glm::glm)

# PUBLIC: the writer takes an interchange::Scene, and a point's influences as one of its meshes has
# them.
# interchange also compiles cgltf's implementation, once for every program. MaterialX is not linked,
# since every game that loads a model links this library.
target_link_libraries(v3dlib_interchange_rig PUBLIC v3dlib_interchange)

# PRIVATE: Rigs.h declares what it names of cgltf without its header. A library that includes any
# other header here adds the directory itself.
target_include_directories(v3dlib_interchange_rig PRIVATE "${V3D_CGLTF_INCLUDE_DIR}")

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
