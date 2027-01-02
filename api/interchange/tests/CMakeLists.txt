# The neutral scene, and what every reader shares. None of it needs a window or a device.
v3d_add_test(interchange
	"TestMain.cxx"
	"InfluenceTest.cxx"
	"RescaleConstraintTest.cxx"
	"RescaleFigureTest.cxx"
	"RescaleTest.cxx"
	"SceneTest.cxx")

target_link_libraries(v3dtest_interchange PRIVATE v3dlib_interchange v3dlib_animation v3dlib_curve v3dlib_material Boost::filesystem)
