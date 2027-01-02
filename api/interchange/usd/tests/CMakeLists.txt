# The USD reader, run against fixture files, and the USD writer, whose stages are read back and
# checked by OpenUSD's validators. None of them needs a window or a device.
v3d_add_test(interchange_usd
	"TestMain.cxx"
	"BlenderTest.cxx"
	"UsdTest.cxx"
	"UsdAttributeTest.cxx"
	"UsdFigureTest.cxx"
	"UsdMaterialTest.cxx"
	"UsdShapeTest.cxx"
	"UsdSkinTest.cxx"
	"UsdWriteMaterialTest.cxx"
	"UsdWriteTest.cxx"
	"Validate.h" "Validate.cxx")

# OpenUSD itself, for the write cases to open what they wrote and validate it with the geometry,
# light, shading, skeleton and utility validators. Boost.Filesystem makes the directory they write
# into, and asset puts a file there to be replaced.
target_link_libraries(v3dtest_interchange_usd PRIVATE v3dlib_interchange_usd v3dlib_interchange_gltf v3dlib_interchange v3dlib_animation v3dlib_asset v3dlib_curve v3dlib_material v3dlib_type
	plug sdf usd usdGeom usdLux usdShade usdSkel usdValidation usdGeomValidators usdLuxValidators usdShadeValidators usdSkelValidators usdUtilsValidators Boost::filesystem Boost::json)
target_compile_definitions(v3dtest_interchange_usd PRIVATE V3D_MATERIALX_LIBRARIES="${MATERIALX_STDLIB_DIR}")
# The plugin that defines UsdPreviewSurface's nodes, which the shader validator holds a shader to.
# OpenUSD installs it apart from the plugins of its libraries.
target_compile_definitions(v3dtest_interchange_usd PRIVATE V3D_USD_SHADERS="$<TARGET_FILE_DIR:usd>/../plugin/usd/usdShaders/resources")
# The write cases include OpenUSD's headers, which include libstdc++'s deprecated <ext/hash_set>
# under GCC. Its #warning would stop the build, so it is off here as it is for the library.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	target_compile_options(v3dtest_interchange_usd PRIVATE "-Wno-deprecated")
endif()
v3d_copy_usd_plugins(v3dtest_interchange_usd)

# The fixtures are the glTF suite's too. make_scene_fixture.py writes scene.usda beside
# scene.glb, make_attributes_fixture.py attributes.usda beside attributes.glb,
# and make_shapes_fixture.py shapes.usda beside shapes.glb. make_skins_fixture.py skins.usda beside
# skins.glb, and make_materials_fixture.py materials.usda beside materials.gltf. Both readers are
# therefore checked against one scene. keyed_root.usda, curves.usda, shape_forms.usda,
# skeleton_forms.usda, networks.usda with looks.mtlx, osl_material.usda and primvars.usda are
# written by hand.
# blender_reads.json is what Blender read from the files BlenderTest.cxx writes, and
# blender_skins_usd.json from those UsdSkinTest.cxx writes, which read_exports.py records.
v3d_copy_directory(v3dtest_interchange_usd fixtures "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/data" "data")
