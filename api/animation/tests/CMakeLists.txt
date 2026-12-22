# Clips, poses, curves and tracks are plain values. The tests need no window, no device, and no
# files copied beside the executable.
v3d_add_test(animation
	"TestMain.cxx"
	"AnimationTest.cxx"
	"CurveTest.cxx"
	"EventTest.cxx"
	"MixerEventTest.cxx"
	"MixerInterpolateTest.cxx"
	"MixerRigTest.cxx"
	"MixerTest.cxx"
	"MixerTimingTest.cxx"
	"PoseTest.cxx"
	"RigTest.cxx"
	"SpriteClipTest.cxx"
	"TrackTest.cxx"
	"constraint/Follow.h"
	"constraint/Idle.h"
	"constraint/IkTest.cxx"
	"constraint/MappingTest.cxx"
	"constraint/OrderTest.cxx"
	"constraint/PathTest.cxx"
	"constraint/RigIkTest.cxx"
	"constraint/RigMappingTest.cxx"
	"constraint/RigPathTest.cxx"
	"constraint/RigTest.cxx"
	"constraint/RigTransformTest.cxx"
	"constraint/SolveTest.cxx"
	"constraint/TransformTest.cxx"
	"constraint/ValuesTest.cxx")

target_link_libraries(v3dtest_animation PRIVATE v3dlib_animation v3dlib_curve v3dlib_type)
