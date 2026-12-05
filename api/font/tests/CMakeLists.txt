v3d_add_test(font
	"TestMain.cxx"
	"BidiTest.cxx"
	"ColourTest.cxx"
	"CurvesTest.cxx"
	"CurveStoreTest.cxx"
	"FallbackChainTest.cxx"
	"FieldTest.cxx"
	"GlyphStoreTest.cxx"
	"ParagraphTest.cxx"
	"ScriptTest.cxx"
	"SegmenterTest.cxx"
	"ShaperTest.cxx"
	"Utf8Test.cxx"
	"VariationTest.cxx")

target_link_libraries(v3dtest_font PRIVATE v3dlib_font v3dlib_log v3dlib_type ${Boost_LIBRARIES} Freetype::Freetype ICU::uc harfbuzz::harfbuzz thorvg::thorvg)

# Every case builds a real face, so the shared font has to sit beside the executable.
v3d_add_shared_data(v3dtest_font)

# The faces in fonts/ are fixtures: one for each colour table and a variable font, written by
# fixtures.ts there.
v3d_copy_directory(v3dtest_font fonts "${CMAKE_CURRENT_SOURCE_DIR}/fonts" "fonts")
