# The glTF reader and writer, run against fixture files. None of them needs a window or a device.
v3d_add_test(interchange_gltf
	"TestMain.cxx"
	"AttributeTest.cxx"
	"MaterialTest.cxx"
	"ReadTest.cxx"
	"ShapeTest.cxx"
	"TangentTest.cxx"
	"WriteMaterialTest.cxx"
	"WriteTest.cxx")

# Boost.Filesystem makes the directory the write cases write into.
target_link_libraries(v3dtest_interchange_gltf PRIVATE v3dlib_asset v3dlib_interchange_gltf v3dlib_interchange v3dlib_material v3dlib_type Boost::filesystem)
target_compile_definitions(v3dtest_interchange_gltf PRIVATE V3D_MATERIALX_LIBRARIES="${MATERIALX_STDLIB_DIR}")

# WriteTest writes its files into written, which the glTF validator then checks.
v3d_validate_gltf(interchange_gltf)

# The fixtures are the USD suite's too. make_scene_fixture.py generates scene.glb with Blender,
# make_attributes_fixture.py attributes.glb, make_shapes_fixture.py shapes.glb and
# make_materials_fixture.py materials.glb and materials.gltf. extensions.gltf, morphs.gltf,
# nodes.gltf, visibility.gltf and uneven.gltf are written by hand.
v3d_copy_directory(v3dtest_interchange_gltf fixtures "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/data" "data")
