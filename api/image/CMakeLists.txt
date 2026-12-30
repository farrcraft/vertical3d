v3d_add_api_library(image
	"format/BmpFileHeader.h" "format/BmpInfoHeader.h" "format/BmpRgbQuad.h"
	"Image.h" "Image.cxx" "Channels.h" "Channels.cxx" "Compare.h" "Compare.cxx" "Crop.h" "Crop.cxx" "Pack.h" "Pack.cxx" "Sprite.h" "Placement.h" "Packing.h" "Unpacking.h" "Factory.h" "Factory.cxx" "File.h" "File.cxx" "format/JpegError.h" "Reader.h" "Reader.cxx" "Writer.h" "Icon.h" "Icon.cxx"
	"TextureAtlas.h" "TextureAtlas.cxx" "reader/Bmp.h" "reader/Bmp.cxx" "reader/Jpeg.h" "reader/Jpeg.cxx"
	"reader/Png.h" "reader/Png.cxx" "reader/Svg.h" "reader/Svg.cxx" "reader/Tga.h" "reader/Tga.cxx" "writer/Bmp.h" "writer/Bmp.cxx"
	"writer/Jpeg.h" "writer/Jpeg.cxx" "writer/Png.h" "writer/Png.cxx" "writer/Tga.h" "writer/Tga.cxx"
	"reader/internal/Cursor.h"
	"writer/internal/Destination.h" "writer/internal/Picture.h" "writer/internal/Reporting.h"
	"writer/internal/TgaFooter.h" "writer/internal/TgaHeader.h"
	"outline/Settings.h" "outline/Trace.h" "outline/Trace.cxx"
	"outline/internal/Grid.h" "outline/internal/Grid.cxx" "outline/internal/Loop.h" "outline/internal/Mask.h" "outline/internal/Mask.cxx"
	"outline/internal/Point.h" "outline/internal/Segment.h" "outline/internal/Segment.cxx" "outline/internal/Simplifier.h" "outline/internal/Simplifier.cxx"
	"outline/internal/Triangle.h" "outline/internal/Walk.h" "outline/internal/Walk.cxx"
)

# PUBLIC: TextureAtlas.h and Pack.h name the log, and every read and encode returns a
# v3d::type::Failure.
target_link_libraries(v3dlib_image PUBLIC v3dlib_log v3dlib_type)

# PRIVATE: Factory resolves paths through boost::filesystem in its source only.
target_link_libraries(v3dlib_image PRIVATE Boost::filesystem)

# glm is named by TextureAtlas.h and outline/Trace.h.
target_link_libraries(v3dlib_image PUBLIC glm::glm)

# PRIVATE: the codecs are reached only from reader/ and writer/. format/JpegError.h includes
# the jpeg header, and only the two jpeg sources and writer/internal/ include it, so no consumer
# needs it. writer/internal/Picture.h includes the png header, and only writer/Png.cxx includes it.
target_link_libraries(v3dlib_image PRIVATE PNG::PNG JPEG::JPEG)

# PRIVATE: only reader/Svg.cxx includes the parser and the rasteriser, which compile in it.
target_link_libraries(v3dlib_image PRIVATE NanoSVG::nanosvg NanoSVG::nanosvgrast)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
