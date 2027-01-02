# Cases that need no window and no device. They test CPU-side code, such as sorting draw items,
# canvas geometry, choosing a swapchain format and decoding a model. Decoding reads files but
# makes no device call, so it is here too. A case that needs a device goes in render_device below.
v3d_add_test(render
	"TestMain.cpp"
	"canvas/CanvasTest.cpp"
	"canvas/DepthOrderTest.cpp"
	"canvas/FigureTest.cpp"
	"canvas/LineCanvasTest.cpp"
	"canvas/WorldCanvasTest.cpp"
	"entity/ParticleTest.cpp"
	"entity/SpriteTest.cpp"
	"frame/FrameTest.cpp"
	"frame/RecorderCheckTest.cpp"
	"frame/SortKeyTest.cpp"
	"frame/SwapchainPresentTest.cpp"
	"lighting/LitSettingsTest.cpp"
	"lighting/ShadowTest.cpp"
	"renderer/ClipTest.cpp"
	"renderer/GradeTest.cpp"
	"resource/DecodedModelTest.cpp"
	"resource/RegistryTest.cpp"
	"resource/UploadQueueTest.cpp"
	"vulkan/device/PortabilityTest.cpp"
	"vulkan/device/ResultTest.cpp"
	"vulkan/frame/CaptureConvertTest.cpp"
	"vulkan/frame/RetirementTest.cpp"
	"vulkan/frame/SwapchainFormatTest.cpp"
	"vulkan/pipeline/FormatsTest.cpp")

target_link_libraries(v3dtest_render PRIVATE v3dlib_render v3dlib_animation v3dlib_ecs v3dlib_image v3dlib_type v3dlib_asset v3dlib_asset_media v3dlib_log Boost::filesystem EnTT::EnTT ${SDL3_LIBRARIES} ${Vulkan_LIBRARIES})

# a model is decoded from a copy of the asset suite's fixtures
target_compile_definitions(v3dtest_render PRIVATE V3D_ASSET_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/../../asset/tests/data")

# A second binary, because these cases need a Vulkan device and the first must run on a machine
# with none. CI provides a software implementation. Where there is no device at all, the binary
# exits with 77, which ctest reports as skipped, not failed. device/TestMain.cpp says why the
# binary exits before the test framework starts.
v3d_add_test(render_device
	"device/TestMain.cpp"
	"device/support/FloatScene.cpp"
	"device/support/Headless.cpp"
	"device/support/Light.cpp"
	"device/support/Reference.cpp"
	"device/support/Shapes.cpp"
	"device/frame/DepthTargetTest.cpp"
	"device/frame/DepthWriteTest.cpp"
	"device/frame/OffscreenFrameTest.cpp"
	"device/frame/ReleaseTest.cpp"
	"device/frame/RenderTargetTest.cpp"
	"device/frame/SceneSetTest.cpp"
	"device/lighting/CascadeTest.cpp"
	"device/lighting/LitCostTest.cpp"
	"device/lighting/LitCrowdTest.cpp"
	"device/lighting/LitFloatTest.cpp"
	"device/lighting/LitFollowTest.cpp"
	"device/lighting/LitPassTest.cpp"
	"device/lighting/LitSceneTest.cpp"
	"device/lighting/LitShadowTest.cpp"
	"device/lighting/LitSparkTest.cpp"
	"device/lighting/LitWorldTest.cpp"
	"device/lighting/SkinTest.cpp"
	"device/renderer/CurveTextTest.cpp"
	"device/renderer/EffectsTest.cpp"
	"device/renderer/FieldEffectTest.cpp"
	"device/renderer/MeterTest.cpp"
	"device/renderer/PostTest.cpp"
	"device/renderer/TextBlendTest.cpp"
	"device/renderer/ToneGradeTest.cpp"
	"device/renderer/ToneTest.cpp"
	"device/renderer/WorldBlendTest.cpp"
	"device/renderer/WorldClipTest.cpp"
	"device/renderer/WorldDepthTest.cpp"
	"device/renderer/WorldFigureTest.cpp"
	"device/renderer/WorldLightTest.cpp"
	"device/renderer/WorldTrianglesTest.cpp"
	"device/renderer/WorldPaintTest.cpp"
	"device/resource/MeshEventsTest.cpp"
	"device/resource/MeshRegistryTest.cpp"
	"device/resource/TextureRequestTest.cpp"
	"device/resource/TextureUpdateTest.cpp"
	"device/resource/UploadBudgetTest.cpp"
	"device/vulkan/device/DeviceDescriptionTest.cpp"
	"device/vulkan/device/InstanceTest.cpp"
	"device/vulkan/frame/TimingsTest.cpp"
	"device/vulkan/memory/AllocatorTest.cpp"
	"device/vulkan/memory/UploaderTest.cpp"
	"device/vulkan/pipeline/DescriptorPoolTest.cpp"
	"device/vulkan/pipeline/PipelineBuilderTest.cpp"
	"device/vulkan/pipeline/TextureArrayTest.cpp"
	"device/vulkan/pipeline/TextureSamplerTest.cpp")

# The tone table is checked against OpenColorIO's own answers, so its cases are built where the
# colour library is. A selection of libraries without it lists the file and does not compile it.
if("colour" IN_LIST V3D_API_BUILD)
	v3d_add_shader(v3dtest_render_device "shaders/tone_error.frag")
	target_link_libraries(v3dtest_render_device PRIVATE v3dlib_colour)
else()
	set_source_files_properties("device/renderer/ToneTest.cpp" PROPERTIES HEADER_FILE_ONLY TRUE)
endif()

# A committed reference image is opened relative to the working directory. v3d_add_test sets
# that to the executable's directory, so the references are copied there.
v3d_copy_directory(v3dtest_render_device references "${CMAKE_CURRENT_SOURCE_DIR}/device/data" "data")

# the case that compiles a depth only pipeline needs a vertex stage of its own, because the
# renderers' shaders belong to v3dlib_render
v3d_add_shader(v3dtest_render_device "shaders/depth.vert")

# a second vertex stage that differs from depth.vert only in its code, so the pipeline cache case
# has two pipelines that differ in one field
v3d_add_shader(v3dtest_render_device "shaders/flat.vert")

# a pipeline that declares a scene set at set 2 and reads nothing else, so the case that binds
# one can show the set reached the draw
v3d_add_shader(v3dtest_render_device "shaders/scene.vert")
v3d_add_shader(v3dtest_render_device "shaders/scene.frag")

# a full-screen pass that copies by position, so the identity case is exact on any implementation
v3d_add_shader(v3dtest_render_device "shaders/copy.frag")

# a full-screen pass that copies by position and scales what it copies, so a case can read light
# brighter than white
v3d_add_shader(v3dtest_render_device "shaders/scaled.frag")

# writes the bytes of one float, so a case can read a target of one texel exactly
v3d_add_shader(v3dtest_render_device "shaders/bits.frag")

# a full-screen pass that writes the colour it is pushed
v3d_add_shader(v3dtest_render_device "shaders/pushed.frag")

# writes the texture at a pushed slot of the array at set 1, so a case can show which texture a
# draw was recorded with
v3d_add_shader(v3dtest_render_device "shaders/albedo.frag")

# the mesh registry's cases load models, and the asset suite already keeps the fixtures
target_compile_definitions(v3dtest_render_device PRIVATE V3D_ASSET_FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/../../asset/tests/data")

target_link_libraries(v3dtest_render_device PRIVATE v3dlib_render v3dlib_animation v3dlib_engine v3dlib_ecs v3dlib_model v3dlib_image v3dlib_asset v3dlib_asset_media v3dlib_log v3dlib_type Boost::filesystem EnTT::EnTT ${SDL3_LIBRARIES} ${Vulkan_LIBRARIES})
set_tests_properties(render_device PROPERTIES SKIP_RETURN_CODE 77)

# A third binary, because these cases present to a window, which needs a display as well as a
# device. Where no window can be made, or nothing can present to it, the binary exits with 77.
v3d_add_test(render_window
	"window/TestMain.cpp"
	"window/Windowed.cpp"
	"window/CaptureTest.cpp"
	"window/AllocationsTest.cpp"
	"window/PresentTest.cpp"
	"window/FullscreenTest.cpp"
	"window/OutputTest.cpp"
	"window/SkipTest.cpp")

target_link_libraries(v3dtest_render_window PRIVATE v3dlib_render v3dlib_image v3dlib_log v3dlib_window v3dlib_type Boost::filesystem ${SDL3_LIBRARIES} ${Vulkan_LIBRARIES})
set_tests_properties(render_window PROPERTIES SKIP_RETURN_CODE 77)
