# SDL's dummy video driver, which opens no window on the desktop and has no Vulkan. The test
# needs no display and no device.
v3d_add_test(window
	"TestMain.cpp"
	"WindowTest.cpp")

target_link_libraries(v3dtest_window PRIVATE v3dlib_window v3dlib_log v3dlib_type SDL3::SDL3 glm::glm)
