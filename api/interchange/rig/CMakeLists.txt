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
	"constraint/SkeletonConstraints.h" "constraint/SkeletonConstraints.cxx"
	"constraint/Words.h" "constraint/Words.cxx"
	"internal/RigAnimation.h" "internal/RigAnimation.cxx"
	"internal/RigFile.h"
	"internal/RigNodes.h"
	"internal/RigReader.h" "internal/RigReader.cxx"
	"internal/Sampled.h" "internal/Sampled.cxx"
	"internal/attachment/Extent.h" "internal/attachment/Extent.cxx"
	"internal/attachment/Skinning.h" "internal/attachment/Skinning.cxx")

# PUBLIC: Rigs.h hands out animation::rig::Rig and its clips, and the readers return a
# type::Failure. Extension.h hands out the JSON of an extension cgltf keeps as text.
target_link_libraries(v3dlib_interchange_rig PUBLIC v3dlib_animation v3dlib_type Boost::json glm::glm)

# PRIVATE: interchange compiles cgltf's implementation, once for every program. MaterialX is not
# linked, since every game that loads a model links this library.
target_link_libraries(v3dlib_interchange_rig PRIVATE v3dlib_interchange)

# PRIVATE: Rigs.h declares what it names of cgltf without its header. A library that includes any
# other header here adds the directory itself.
target_include_directories(v3dlib_interchange_rig PRIVATE "${V3D_CGLTF_INCLUDE_DIR}")

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
