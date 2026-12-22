# The USD reader, run against fixture files, and the USD writer, whose stages are read back and
# checked by OpenUSD's validators. None of them needs a window or a device.
v3d_add_test(interchange_usd
	"TestMain.cxx"
	"UsdTest.cxx"
	"UsdAttributeTest.cxx"
	"UsdMaterialTest.cxx"
	"UsdWriteTest.cxx")

# OpenUSD itself, for the write cases to open what they wrote and validate it with the geometry,
# light and utility validators. Boost.Filesystem
# makes the directory they write into.
target_link_libraries(v3dtest_interchange_usd PRIVATE v3dlib_interchange_usd v3dlib_interchange_gltf v3dlib_interchange v3dlib_curve v3dlib_material v3dlib_type
	usd usdGeom usdLux usdValidation usdGeomValidators usdLuxValidators usdShadeValidators usdUtilsValidators Boost::filesystem)
target_compile_definitions(v3dtest_interchange_usd PRIVATE V3D_MATERIALX_LIBRARIES="${MATERIALX_STDLIB_DIR}")
# The write cases include OpenUSD's headers, which include libstdc++'s deprecated <ext/hash_set>
# under GCC. Its #warning would stop the build, so it is off here as it is for the library.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	target_compile_options(v3dtest_interchange_usd PRIVATE "-Wno-deprecated")
endif()
v3d_copy_usd_plugins(v3dtest_interchange_usd)

# The fixtures are the glTF suite's too: make_scene_fixture.py writes scene.usda beside
# scene.glb, make_attributes_fixture.py attributes.usda beside attributes.glb, and
# make_materials_fixture.py materials.usda beside materials.gltf, so both readers are checked
# against one scene. keyed_root.usda, curves.usda, networks.usda with looks.mtlx, osl_material.usda
# and primvars.usda are written by hand.
v3d_copy_directory(v3dtest_interchange_usd fixtures "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/data" "data")
