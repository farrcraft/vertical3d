v3d_add_api_library(image_production
	"Encode.h" "Encode.cxx"
	"Header.h"
	"Picture.h"
	"Read.h" "Read.cxx"
	"internal/Formats.h"
	"internal/MergedFile.h" "internal/MergedFile.cxx"
	"internal/Range.h"
	"internal/Selection.h"
	"internal/Source.h"
	"internal/Types.h"
	"layer/Attributes.h"
	"layer/BlendMode.h"
	"layer/Layer.h"
	"layer/Locate.h" "layer/Locate.cxx"
	"layer/Mask.h"
	"layer/Omission.h"
	"layer/Painting.h"
	"layer/Read.h" "layer/Read.cxx"
	"layer/Section.h"
	"layer/internal/Blend.h"
	"layer/internal/Bounds.h"
	"layer/internal/Cursor.h" "layer/internal/Cursor.cxx"
	"layer/internal/Extent.h"
	"layer/internal/MaskChoice.h" "layer/internal/MaskChoice.cxx"
	"layer/internal/Reader.h" "layer/internal/Reader.cxx"
	"layer/internal/Record.h"
	"layer/internal/Records.h" "layer/internal/Records.cxx"
	"layer/internal/Softening.h"
	"layer/internal/Tag.h"
	"layer/internal/TagHead.h"
	"layer/internal/Text.h" "layer/internal/Text.cxx"
	"layer/internal/Unpack.h" "layer/internal/Unpack.cxx")

# PUBLIC: a picture holds an image::Image, a file that is not read says why by a type::Failure, and
# an image's size is a glm vector.
target_link_libraries(v3dlib_image_production PUBLIC v3dlib_image v3dlib_type glm::glm)

# PRIVATE: only the sources and the headers in internal/ include OpenImageIO, and only the sources
# name the linear spaces an EXR file's chromaticities can be of. zlib inflates a layer's ZIP
# channels.
target_link_libraries(v3dlib_image_production PRIVATE v3dlib_colour OpenImageIO::OpenImageIO ZLIB::ZLIB)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
