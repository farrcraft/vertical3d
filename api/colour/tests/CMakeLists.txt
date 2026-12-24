# The colour library, against OpenColorIO's own answers.
v3d_add_test(colour
	"TestMain.cxx"
	"ColourTest.cxx")

# OpenColorIO itself, for the cases to convert through and to write configurations with.
target_link_libraries(v3dtest_colour PRIVATE v3dlib_colour v3dlib_type OpenColorIO::OpenColorIO Boost::filesystem glm::glm)
