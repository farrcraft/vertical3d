v3d_add_api_library(colour
	"Chromaticities.h"
	"Config.h" "Config.cxx"
	"Inputs.h" "Inputs.cxx"
	"Transform.h" "Transform.cxx"
	"internal/Configuration.h"
	"internal/Processor.h")

# PUBLIC: a configuration says why it cannot be used or cannot convert by a type::Failure, and a
# transform takes and gives glm vectors.
target_link_libraries(v3dlib_colour PUBLIC v3dlib_type glm::glm)

# PRIVATE: only the sources and the headers in internal/ include OpenColorIO.
target_link_libraries(v3dlib_colour PRIVATE OpenColorIO::OpenColorIO)

# The tool is for work on this repository, so it is built with the tests and not for a consumer.
if(V3D_BUILD_TESTS)
	add_subdirectory("tools/displaylight")
	add_subdirectory("tests")
endif()
