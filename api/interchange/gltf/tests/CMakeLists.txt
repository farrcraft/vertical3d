# The glTF reader and writer, run against fixture files. None of them needs a window or a device.
v3d_add_test(interchange_gltf
	"TestMain.cxx"
	"AttributeTest.cxx"
	"ClipTest.cxx"
	"ConstraintTest.cxx"
	"FigureTest.cxx"
	"MaterialTest.cxx"
	"ReadTest.cxx"
	"ShapeTest.cxx"
	"SkinTest.cxx"
	"TangentTest.cxx"
	"WriteFigureTest.cxx"
	"WriteMaterialTest.cxx"
	"WriteTest.cxx")

# Boost.Filesystem makes the directory the write cases write into. SkinTest holds what the writer
# makes to the skeleton a game loads, which asset_media reads and animation poses. FigureTest holds
# a scene's figures to the rigs a game loads, and WriteFigureTest what the writer makes of them.
# ClipTest holds a scene's clips to those a game plays, and ConstraintTest its constraints to the
# poses a game solves.
target_link_libraries(v3dtest_interchange_gltf PRIVATE v3dlib_animation v3dlib_asset v3dlib_asset_media v3dlib_curve v3dlib_interchange_gltf v3dlib_interchange v3dlib_log v3dlib_material v3dlib_model v3dlib_type
	Boost::filesystem Boost::json)
target_compile_definitions(v3dtest_interchange_gltf PRIVATE V3D_MATERIALX_LIBRARIES="${MATERIALX_STDLIB_DIR}")

# WriteTest writes its files into written, which the glTF validator then checks.
v3d_validate_gltf(interchange_gltf)

# The fixtures are the USD suite's too. make_scene_fixture.py generates scene.glb with Blender,
# make_attributes_fixture.py attributes.glb, make_shapes_fixture.py shapes.glb,
# make_skins_fixture.py skins.glb and skins.json, make_clips_fixture.py clips.glb, and
# make_materials_fixture.py materials.glb and materials.gltf. extensions.gltf, morphs.gltf,
# nodes.gltf, skins.gltf, uneven.gltf and visibility.gltf are written by hand. read_exports.py
# records blender_skins.json from what SkinTest writes.
v3d_copy_directory(v3dtest_interchange_gltf fixtures "${CMAKE_CURRENT_SOURCE_DIR}/../../tests/data" "data")

# The rigs are the asset suite's, which api/asset/tests/generators/make_rig_fixtures.py makes in
# Blender.
v3d_copy_directory(v3dtest_interchange_gltf rigs "${CMAKE_CURRENT_SOURCE_DIR}/../../../asset/tests/data/rigs" "data/rigs")

# A skeleton with constraints, which make_constraint_fixture.py makes beside them.
v3d_copy_directory(v3dtest_interchange_gltf skeletons "${CMAKE_CURRENT_SOURCE_DIR}/../../../asset/tests/data/skins" "data/skeletons")
