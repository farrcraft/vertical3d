v3d_add_api_library(animation
	"Channel.h"
	"Clip.h" "Clip.cxx"
	"Clock.h" "Clock.cxx"
	"Curve.h" "Curve.cxx"
	"Event.h" "Event.cxx"
	"Fades.h" "Fades.cxx"
	"Mixer.h" "Mixer.cxx"
	"Pose.h" "Pose.cxx"
	"Skeleton.h" "Skeleton.cxx"
	"SpriteClip.h" "SpriteClip.cxx"
	"Track.h"
	"internal/Segment.h"
	"internal/Steps.h"
	"rig/Clip.h"
	"rig/Image.h"
	"rig/Joint.h"
	"rig/Layers.h" "rig/Layers.cxx"
	"rig/Outline.h" "rig/Outline.cxx"
	"rig/Part.h" "rig/Part.cxx"
	"rig/Pose.h" "rig/Pose.cxx"
	"rig/Rig.h"
	"rig/Skin.h"
	"rig/Slot.h"
	"rig/attachment/BoundingBox.h"
	"rig/attachment/Clipping.h"
	"rig/attachment/Images.h"
	"rig/attachment/LinkedMesh.h"
	"rig/attachment/Mesh.h"
	"rig/attachment/Path.h"
	"rig/attachment/Point.h"
	"rig/attachment/Region.h"
	"rig/attachment/Vertices.h"
	"rig/internal/Figure.h" "rig/internal/Figure.cxx"
	"rig/internal/Images.h"
	"rig/internal/Mix.h" "rig/internal/Mix.cxx"
	"rig/internal/PartList.h"
	"rig/internal/Reach.h"
	"rig/internal/Sample.h" "rig/internal/Sample.cxx"
)

# PUBLIC: every header here holds glm values, and Curve, Event, Track and SpriteClip return the
# type library's failure from validate().
target_link_libraries(v3dlib_animation PUBLIC glm::glm v3dlib_type)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
