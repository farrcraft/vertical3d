# The production image library, against files made by hand rather than through OpenImageIO, and the
# image library's own fixtures.
v3d_add_test(image_production
	"TestMain.cxx"
	"EncodeTest.cxx"
	"ReadTest.cxx")

target_link_libraries(v3dtest_image_production PRIVATE v3dlib_image_production v3dlib_image v3dlib_type Boost::filesystem glm::glm)

# The library reads a path as it is given. v3d_add_test runs the suite in the executable's
# directory, so the fixtures are copied there. The image library's go beside them.
v3d_copy_directory(v3dtest_image_production fixtures "${CMAKE_CURRENT_SOURCE_DIR}/data" "production")
v3d_copy_directory(v3dtest_image_production image_fixtures "${V3D_ROOT}/api/image/tests/data" "data")
