# The production image library, against files made by hand rather than through OpenImageIO, and the
# image library's own fixtures.
v3d_add_test(image_production
	"TestMain.cxx"
	"EncodeTest.cxx"
	"ReadTest.cxx"
	"layer/LocateTest.cxx"
	"layer/ReadTest.cxx")

# OpenImageIO, because the layers' cases compare their pixels with what it reads.
target_link_libraries(v3dtest_image_production PRIVATE v3dlib_image_production v3dlib_image v3dlib_type OpenImageIO::OpenImageIO Boost::filesystem glm::glm)

# The library reads a path as it is given. v3d_add_test runs the suite in the executable's
# directory, so the fixtures are copied there. The image library's go beside them.
v3d_copy_directory(v3dtest_image_production fixtures "${CMAKE_CURRENT_SOURCE_DIR}/data" "production")
v3d_copy_directory(v3dtest_image_production image_fixtures "${V3D_ROOT}/api/image/tests/data" "data")

# The fuzz target for the layers of PSD and PSB files. The layered fixtures are its corpus.
v3d_add_fuzzer(psd "fuzz/PsdFuzzer.cxx" LIBRARIES v3dlib_image_production CORPUS "${CMAKE_CURRENT_SOURCE_DIR}/data/layers")
