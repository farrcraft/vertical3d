v3d_add_api_library(font
	"face/Library.h" "face/Library.cxx"
	"face/Axis.h"
	"face/Face.h" "face/Face.cxx"
	"face/Glyph.h"
	"face/Metrics.h"
	"face/Style.h"
	"face/Family.h" "face/Family.cxx"
	"face/FallbackChain.h" "face/FallbackChain.cxx"
	"face/Variation.h"
	"text/Utf8.h" "text/Utf8.cxx"
	"text/Segmenter.h" "text/Segmenter.cxx"
	"text/Bidi.h" "text/Bidi.cxx"
	"text/shaping/Feature.h"
	"text/shaping/Glyph.h"
	"text/shaping/Run.h"
	"text/shaping/Shaper.h" "text/shaping/Shaper.cxx"
	"text/shaping/Cache.h" "text/shaping/Cache.cxx"
	"text/style/Effect.h"
	"text/style/Style.h" "text/style/Style.cxx"
	"text/style/Range.h"
	"text/style/ParagraphStyle.h"
	"text/shaping/Text.h"
	"text/Paragraph.h" "text/Paragraph.cxx"
	"text/internal/BidiHandle.h" "text/internal/BidiHandle.cxx"
	"text/internal/BreakHandle.h" "text/internal/BreakHandle.cxx"
	"text/internal/Icu.h"
	"text/internal/Measure.h" "text/internal/Measure.cxx"
	"text/internal/MetricsCache.h" "text/internal/MetricsCache.cxx"
	"text/internal/Span.h"
	"glyph/Store.h" "glyph/Store.cxx"
	"glyph/Rasterize.h" "glyph/Rasterize.cxx"
	"glyph/Field.h" "glyph/Field.cxx"
	"glyph/curve/Quadratic.h"
	"glyph/curve/Glyph.h" "glyph/curve/Glyph.cxx"
	"glyph/curve/Curves.h" "glyph/curve/Curves.cxx"
	"glyph/curve/Store.h" "glyph/curve/Store.cxx"
	"glyph/colour/Tables.h" "glyph/colour/Tables.cxx"
	"glyph/colour/Clip.h"
	"glyph/colour/Stop.h"
	"glyph/colour/Fill.h"
	"glyph/colour/Image.h"
	"glyph/colour/Layer.h"
	"glyph/colour/Glyph.h" "glyph/colour/Glyph.cxx"
	"glyph/colour/Paint.h" "glyph/colour/Paint.cxx"
	"glyph/colour/internal/PaintGrid.h" "glyph/colour/internal/PaintGrid.cxx"
	"glyph/colour/internal/PaintWalk.h" "glyph/colour/internal/PaintWalk.cxx"
	"glyph/internal/SlotBitmap.h" "glyph/internal/SlotBitmap.cxx"
	"internal/LibraryHandle.h" "internal/LibraryHandle.cxx"
	"internal/FaceHandle.h" "internal/FaceHandle.cxx"
	"internal/Composite.h" "internal/Composite.cxx"
	"internal/OutlineHandle.h"
	"internal/StrokerHandle.h"
	"internal/OutlineReader.h" "internal/OutlineReader.cxx"
	"internal/CurveBuilder.h" "internal/CurveBuilder.cxx"
	"internal/SvgDocument.h"
	"internal/SvgReader.h" "internal/SvgReader.cxx"
	"internal/SvgDocuments.h" "internal/SvgDocuments.cxx")

# PUBLIC: its headers include Logger.h and Failure.h, so its consumers compile them too.
target_link_libraries(v3dlib_font PUBLIC v3dlib_log v3dlib_type glm::glm)
# PRIVATE: only the colour glyphs' source reads a PNG.
target_link_libraries(v3dlib_font PRIVATE v3dlib_image)
# PRIVATE: face/Library.h, face/Face.h, text/Segmenter.h and text/Bidi.h hide FreeType and ICU
# behind forward-declared classes. Only the sources and the internal/ headers include
# them, and ThorVG.
target_link_libraries(v3dlib_font PRIVATE Freetype::Freetype harfbuzz::harfbuzz ICU::uc ICU::data thorvg::thorvg)

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
