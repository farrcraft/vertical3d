v3d_add_api_library(animation
	"Channel.h"
	"Clip.h" "Clip.cxx"
	"Clock.h" "Clock.cxx"
	"Curve.h" "Curve.cxx"
	"Pose.h" "Pose.cxx"
	"Skeleton.h" "Skeleton.cxx"
	"SpriteClip.h" "SpriteClip.cxx"
	"Track.h"
	"internal/Segment.h"
)

# PUBLIC: every header here holds glm values, and Curve, Track and SpriteClip return the type
# library's failure from validate().
target_link_libraries(v3dlib_animation PUBLIC glm::glm v3dlib_type)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
