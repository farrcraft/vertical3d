# The colour library, against OpenColorIO's own answers.
v3d_add_test(colour
	"TestMain.cxx"
	"ColourTest.cxx"
	"DisplayLightTest.cxx"
	"../tools/displaylight/Shader.h" "../tools/displaylight/Shader.cxx")

# OpenColorIO itself, for the cases to convert through and to write configurations with.
target_link_libraries(v3dtest_colour PRIVATE v3dlib_colour v3dlib_type OpenColorIO::OpenColorIO Boost::filesystem glm::glm)

# the shader colour_displaylight wrote, which a case compares with what it writes now
target_compile_definitions(v3dtest_colour PRIVATE V3D_TONE_SHADER="${V3D_ROOT}/api/render/shaders/tone/aces.glsl")
