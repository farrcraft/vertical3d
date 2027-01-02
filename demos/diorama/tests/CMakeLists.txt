# The village's layout and its sun need neither a window nor a device, and every model it places
# is decoded here as the renderer would read it, with no upload. The engine is built so its
# commands can be checked against the bindings and the menu the diorama ships, and is never
# started. The device
# suite below covers the village, and nothing covers the renderer, which needs a window.
v3d_add_test(diorama
	"TestMain.cxx"
	"BindingsTest.cxx"
	"LayoutTest.cxx"
	"PlayingTest.cxx"
	"../src/Diorama.cxx"
	"../src/Layout.cxx"
	"../src/Playing.cxx"
	"../src/Renderer.cxx"
	"../src/Village.cxx")

target_link_libraries(v3dtest_diorama PRIVATE
	v3dlib_animation
	v3dlib_asset
	v3dlib_asset_media
	v3dlib_audio
	v3dlib_ecs
	v3dlib_engine
	v3dlib_event
	v3dlib_font
	v3dlib_image
	v3dlib_input
	v3dlib_log
	v3dlib_model
	v3dlib_render
	v3dlib_shell
	v3dlib_type
	v3dlib_ui
	v3dlib_window)

# the robot is the editor's export of its example, whose texture set the example keeps
target_compile_definitions(v3dtest_diorama PRIVATE
	V3D_ROBOT_BASE_COLOR="${CMAKE_SOURCE_DIR}/vertical3d/data/scripts/examples/robot/Robot_base_color.png")

v3d_copy_data(v3dtest_diorama app "${CMAKE_CURRENT_SOURCE_DIR}/../data")

# The cases that draw the village on a device, through the render device suite's headless device.
# Where there is no device the binary exits with 77, which ctest reports as a skip.
v3d_add_test(diorama_device
	"device/TestMain.cxx"
	"device/VillageTest.cxx"
	"../src/Layout.cxx"
	"../src/Playing.cxx"
	"../src/Village.cxx"
	"../../../api/render/tests/device/support/Headless.cpp")

target_link_libraries(v3dtest_diorama_device PRIVATE
	v3dlib_animation
	v3dlib_asset
	v3dlib_asset_media
	v3dlib_ecs
	v3dlib_font
	v3dlib_image
	v3dlib_log
	v3dlib_render
	v3dlib_type
	v3dlib_ui)

v3d_copy_data(v3dtest_diorama_device app "${CMAKE_CURRENT_SOURCE_DIR}/../data")
v3d_add_shared_data(v3dtest_diorama_device)
set_tests_properties(diorama_device PROPERTIES SKIP_RETURN_CODE 77)
