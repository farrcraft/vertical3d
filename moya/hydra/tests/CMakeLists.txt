# The delegate's suite. It loads hdMoya through Plug, as a host does, and drives it with a stage's
# scene index, a render index and a render pass. It needs neither a window nor a GPU.
v3d_add_test(moya_hydra
	"TestMain.cxx"
	"Hosted.h" "Hosted.cxx"
	"CamerasTest.cxx"
	"EditsTest.cxx"
	"FiguresTest.cxx"
	"GeometryTest.cxx"
	"LightsTest.cxx"
	"MaterialsTest.cxx"
	"MotionTest.cxx"
	"PluginTest.cxx"
	"SettingsTest.cxx"
	"SkinsTest.cxx"
	"VolumesTest.cxx")

# PRIVATE: the suite is a Hydra host. It makes a stage through usd and sdf, and its scene index
# through usdImaging, under hdsi's scene globals. It bakes a skinned stage through usdSkel. It
# registers the module through plug and finds itself through arch. It drives hd's render index,
# render pass and buffers, framed through cameraUtil, with values of gf, vt and tf. Its main waits
# for TBB's threads, which the delegate's render starts. It writes a stage beside its textures
# through Boost.Filesystem, with Boost.System's error codes. It measures normals with glm.
target_link_libraries(v3dtest_moya_hydra PRIVATE arch cameraUtil gf hd hdsi plug sdf tf usd usdImaging usdSkel vt TBB::tbb Boost::filesystem Boost::headers glm::glm)
target_compile_definitions(v3dtest_moya_hydra PRIVATE ${V3D_MOYA_HYDRA_DEFINITIONS} V3D_MOYA_HYDRA_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
target_compile_options(v3dtest_moya_hydra PRIVATE ${V3D_MOYA_HYDRA_OPTIONS})

# The suite loads hdMoya from beside itself, and OpenUSD's plugins, the CPU device's libraries and
# MaterialX's standard libraries from beside itself too, as moya does.
v3d_moya_hydra_plugin(v3dtest_moya_hydra)
v3d_copy_usd_plugins(v3dtest_moya_hydra)
v3d_moya_cpu_libraries(v3dtest_moya_hydra)
v3d_moya_materialx_libraries(v3dtest_moya_hydra)

# With OSL on, the suite loads moya_osl from beside itself, and renders the OSL scene of moya's
# data on each device. With the HIP back end on, its GPU is the HIP device, whose libraries are
# beside it too.
if(V3D_MOYA_OSL)
	v3d_moya_osl_library(v3dtest_moya_hydra)
	target_compile_definitions(v3dtest_moya_hydra PRIVATE V3D_MOYA_OSL V3D_MOYA_HYDRA_MATERIALS_OSL="${CMAKE_CURRENT_SOURCE_DIR}/../../tests/data/materials/materials-osl.usda")
endif()
if(V3D_MOYA_HIP)
	v3d_moya_hip_libraries(v3dtest_moya_hydra)
endif()

# A build that names Blender and builds moya's add-on for it renders a scene in Blender with the
# add-on, which Blender loads from the build tree through BLENDER_USER_SCRIPTS. The case reads
# Blender's picture through OpenEXR.
if(V3D_BLENDER AND TARGET moya_blender)
	add_dependencies(v3dtest_moya_hydra moya_blender)
	target_link_libraries(v3dtest_moya_hydra PRIVATE OpenEXR::OpenEXR)
	target_compile_definitions(v3dtest_moya_hydra PRIVATE V3D_MOYA_BLENDER="${V3D_BLENDER}" V3D_MOYA_BLENDER_SCRIPTS="$<TARGET_PROPERTY:moya_blender,V3D_SCRIPTS>")
endif()
