# The ui is testable without a window or a device: ComponentRenderer draws onto a
# realtime::canvas::Canvas, which is cpu side, and takes text measuring and writing as callbacks.
v3d_add_test(ui
	"TestMain.cpp"
	"ArrangerTest.cpp"
	"FocusTest.cpp"
	"HeldTest.cpp"
	"ImageTest.cpp"
	"KeyboardDriveTest.cpp"
	"LayoutTest.cpp"
	"TransitionTest.cpp"
	"component/CheckBoxTest.cpp"
	"component/ScrollbarTest.cpp"
	"component/SelectListTest.cpp"
	"component/SliderTest.cpp"
	"component/TabBarTest.cpp"
	"component/TextBoxTest.cpp"
	"component/ToolbarTest.cpp"
	"component/TypeTest.cpp"
	"component/menu/MenuBarDrawingTest.cpp"
	"component/menu/MenuBarKeyboardTest.cpp"
	"component/menu/MenuBarPointerTest.cpp"
	"component/menu/MenuItemsTest.cpp"
	"graph/GraphTest.cpp"
	"immediate/ImmediateColourTest.cpp"
	"immediate/ImmediateInputTest.cpp"
	"immediate/ImmediatePanelTest.cpp"
	"immediate/ImmediatePopupTest.cpp"
	"immediate/ImmediateTableTest.cpp"
	"immediate/ImmediateTest.cpp"
	"immediate/ImmediateTextFieldTest.cpp"
	"immediate/ImmediateWindowTest.cpp"
	"input/CursorTest.cpp"
	"input/LineEditTest.cpp"
	"loader/DocumentTest.cpp"
	"paint/ComponentRendererTest.cpp"
	"paint/CurveTextTest.cpp"
	"paint/GlyphPagesTest.cpp"
	"paint/PainterTest.cpp"
	"paint/PaletteTest.cpp"
	"paint/TextRendererTest.cpp"
	"shell/FileChooserTest.cpp"
	"shell/FileDialogTest.cpp"
	"shell/GameMenuTest.cpp"
	"shell/PromptTest.cpp"
	"shell/ScreenTest.cpp"
	"shell/ShellKeyboardTest.cpp"
	"shell/StatisticsOverlayTest.cpp"
	"shell/TooltipTest.cpp"
	"style/ResolverTest.cpp"
	"style/ThemeTest.cpp")

target_link_libraries(v3dtest_ui PRIVATE
	v3dlib_ui
	v3dlib_window
	v3dlib_font
	v3dlib_render
	v3dlib_log
	v3dlib_event
	v3dlib_asset
	v3dlib_type
	EnTT::EnTT
	${Boost_LIBRARIES}
	${SDL3_LIBRARIES}
	${Vulkan_LIBRARIES}
	Freetype::Freetype)

# TextRendererTest packs real glyphs, so the shared font has to sit beside the executable.
v3d_add_shared_data(v3dtest_ui)

# The faces in fonts/ are fixtures: a monospaced face the cases measure predictably, and a face
# that sets Hebrew. The editor's suite copies them too. The font library's fixtures are copied
# beside them. Its colour faces draw an emoji's layers, its gradients, and its picture, and its
# variable face is drawn at a weight.
v3d_copy_directory(v3dtest_ui fonts "${CMAKE_CURRENT_SOURCE_DIR}/fonts" "fonts")
v3d_copy_directory(v3dtest_ui font_library "${V3D_ROOT}/api/font/tests/fonts" "fonts")

# The cases that draw text on a device, through the render device suite's headless device. Where
# there is no device the binary exits with 77, which ctest reports as a skip.
v3d_add_test(ui_device
	"device/TestMain.cpp"
	"device/ScriptTextTest.cpp"

	"../../render/tests/device/support/Headless.cpp")

target_link_libraries(v3dtest_ui_device PRIVATE
	v3dlib_ui
	v3dlib_font
	v3dlib_render
	v3dlib_image
	v3dlib_asset
	v3dlib_log
	v3dlib_type)
set_tests_properties(ui_device PROPERTIES SKIP_RETURN_CODE 77)

# The text is drawn from the faces in the shared data directory.
v3d_add_shared_data(v3dtest_ui_device)

# The cases that need a window to present to, through the render window suite's fixture. Where
# no window can be made, or nothing can present to it, the binary exits with 77.
v3d_add_test(ui_window
	"window/TestMain.cpp"
	"window/FileDialogTest.cpp"
	"window/ScreenTest.cpp"

	"../../render/tests/window/Windowed.cpp")

target_link_libraries(v3dtest_ui_window PRIVATE
	v3dlib_ui
	v3dlib_render
	v3dlib_window
	v3dlib_asset
	v3dlib_log
	v3dlib_type
	Boost::filesystem
	${SDL3_LIBRARIES})
set_tests_properties(ui_window PROPERTIES SKIP_RETURN_CODE 77)

# The screen's text is set in the shared data directory's faces.
v3d_add_shared_data(v3dtest_ui_window)
