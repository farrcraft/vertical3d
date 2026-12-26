# V3D_rig read from the asset suite's rigs. None of it needs a window or a device.
v3d_add_test(interchange_rig
	"TestMain.cxx"
	"RigsTest.cxx")

target_link_libraries(v3dtest_interchange_rig PRIVATE v3dlib_interchange_rig v3dlib_interchange v3dlib_animation v3dlib_type
	Boost::filesystem Boost::json)

# The fixtures are the asset suite's, which api/asset/tests/generators/make_rig_fixtures.py makes in
# Blender.
v3d_copy_directory(v3dtest_interchange_rig fixtures "${CMAKE_CURRENT_SOURCE_DIR}/../../../asset/tests/data/rigs" "data/rigs")
