# The engine without a window: the feature mask, the config and mappings initialize() reads,
# and the quit flag the loop stops on. No test asks for Feature::Window, which would need SDL
# and a device.
v3d_add_test(engine
	"TestMain.cpp"
	"ApplicationTest.cpp"
	"BundleTest.cpp"
	"FeatureTest.cpp"
	"AccumulatorTest.cpp"
	"StatisticsTest.cpp"
	"engine/StartupTest.cpp"
	"engine/BindingsTest.cpp"
	"engine/EventsTest.cpp"
	"engine/LoopTest.cpp"
	"SettingsTest.cpp"
	"IsometricControllerTest.cpp"
	"CameraProfilesTest.cpp"
	"WindowSizeTest.cpp"
	"LaunchTest.cpp")

# SDL3: the tests build SDL_Event values directly.
target_link_libraries(v3dtest_engine PRIVATE
	v3dlib_engine
	v3dlib_ecs
	v3dlib_asset
	v3dlib_event
	v3dlib_log
	v3dlib_input
	v3dlib_type
	v3dlib_version
	v3dlib_window
	glm::glm
	EnTT::EnTT
	${Boost_LIBRARIES}
	${SDL3_LIBRARIES}
	${PNG_LIBRARIES}
	JPEG::JPEG
	Freetype::Freetype
	Vulkan::Vulkan)

# A fixture is an app path, not a data path: initialize() appends "data/" to it. The asset
# manager resolves a relative path against the working directory, and v3d_add_test sets that
# to the executable's directory.
v3d_copy_directory(v3dtest_engine fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" "fixtures")
