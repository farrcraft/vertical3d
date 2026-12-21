v3d_add_api_library(image_production
	"Encode.h" "Encode.cxx"
	"Header.h"
	"Picture.h"
	"Read.h" "Read.cxx"
	"internal/Formats.h"
	"internal/Range.h"
	"internal/Selection.h"
	"internal/Source.h"
	"internal/Types.h")

# PUBLIC: a picture holds an image::Image, a file that is not read says why by a type::Failure, and
# an image's size is a glm vector.
target_link_libraries(v3dlib_image_production PUBLIC v3dlib_image v3dlib_type glm::glm)

# PRIVATE: only the sources and the headers in internal/ include OpenImageIO, and only the sources
# name the linear spaces an EXR file's chromaticities can be of.
target_link_libraries(v3dlib_image_production PRIVATE v3dlib_colour OpenImageIO::OpenImageIO)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
