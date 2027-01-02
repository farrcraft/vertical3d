# The controller is built so its commands can be checked against the bindings the editor
# ships, and is started only headless, with no window.
v3d_add_test(vertical3d
	"TestMain.cxx"
	"BindingsTest.cxx"
	"HeadlessTest.cxx"
	"support/Arms.h"
	"support/CutOut.h"
	"support/Deformers.h"
	"support/Dialogs.h"
	"support/Figures.h"
	"support/figure/Arm.h"
	"support/figure/Example.h"
	"support/figure/Fan.h"
	"support/figure/Halves.h"
	"support/figure/MeshBench.h"
	"support/figure/Painted.h"
	"support/figure/Sleeve.h"
	"support/Look.h"
	"support/Pictures.h"
	"support/Exports.h" "support/Exports.cxx"
	"support/Evaluations.h" "support/Evaluations.cxx"
	"support/Headless.h" "support/Headless.cxx"
	"support/Limb.h"
	"support/constraint/Hold.h"
	"support/constraint/Reach.h"
	"support/render/Framed.h" "support/render/Framed.cxx"

	"view/AreaLayoutTest.cxx"
	"view/AreaViewsTest.cxx"
	"view/AreaFrameTest.cxx"
	"view/ViewOverlayTest.cxx"
	"view/ConstructionPlaneTest.cxx"
	"view/RenderedViewsTest.cxx"
	"view/ViewPortTest.cxx"
	"view/ThroughTest.cxx"
	"view/ViewportStateTest.cxx"
	"view/figure/FiguresTest.cxx"
	"view/figure/ImagesTest.cxx"
	"view/game/ReadoutTest.cxx"
	"view/weight/MarksTest.cxx"

	"scene/ItemTest.cxx"
	"scene/ComponentsTest.cxx"
	"scene/CurvePartsTest.cxx"
	"scene/SceneTest.cxx"
	"scene/FiguresTest.cxx"
	"scene/SlotsTest.cxx"
	"scene/game/ShapesTest.cxx"
	"scene/game/TranslationTest.cxx"
	"scene/figure/PixelsTest.cxx"
	"scene/figure/RenderedTest.cxx"
	"scene/figure/RigsTest.cxx"
	"scene/figure/SurfacesTest.cxx"
	"scene/figure/TranslationTest.cxx"
	"scene/item/flat/EdgesTest.cxx"
	"scene/item/flat/FigureTest.cxx"
	"scene/item/flat/JointTest.cxx"
	"scene/item/JointTest.cxx"
	"scene/item/lattice/CageTest.cxx"
	"scene/MaterialsTest.cxx"
	"scene/constraint/OrderTest.cxx"
	"scene/constraint/RulesTest.cxx"
	"scene/constraint/SceneTest.cxx"
	"scene/constraint/SolvedTest.cxx"
	"scene/deform/BlendTest.cxx"
	"scene/deform/LatticeTest.cxx"
	"scene/deform/ReferenceTest.cxx"
	"scene/deform/ShapeTest.cxx"
	"scene/deform/SkinTest.cxx"
	"scene/deform/StackTest.cxx"
	"scene/deform/wrap/NearestTest.cxx"
	"scene/deform/wrap/WrapTest.cxx"
	"scene/evaluation/EvaluationTest.cxx"
	"scene/evaluation/EvaluatorTest.cxx"
	"scene/evaluation/PlaybackTest.cxx"
	"scene/evaluation/ShotTest.cxx"
	"scene/evaluation/SkinnedTest.cxx"
	"scene/evaluation/GroupsTest.cxx"
	"scene/evaluation/ThreadsTest.cxx"
	"scene/PropertiesTest.cxx"
	"scene/CreateItemTest.cxx"
	"scene/exchange/ImportTest.cxx"
	"scene/exchange/ImportAttributesTest.cxx"
	"scene/exchange/ExportTest.cxx"
	"scene/exchange/ExportDeformedTest.cxx"
	"scene/exchange/ExportJointTest.cxx"
	"scene/exchange/ExportLatticeTest.cxx"
	"scene/exchange/ExportSkinTest.cxx"
	"scene/exchange/ExportWrapTest.cxx"
	"scene/exchange/FitTest.cxx"
	"scene/exchange/ImportSkinTest.cxx"
	"scene/exchange/cutout/ExportedTest.cxx"
	"scene/exchange/cutout/FiguresTest.cxx"
	"scene/exchange/painted/ArrangementTest.cxx"
	"scene/exchange/painted/FigureTest.cxx"
	"scene/exchange/painted/LayersTest.cxx"
	"scene/exchange/painted/TagsTest.cxx"
	"scene/exchange/painted/again/MatchTest.cxx"
	"scene/exchange/painted/again/ReadingTest.cxx"
	"scene/exchange/drawn/DrawnTest.cxx"
	"scene/exchange/shape/BeneathTest.cxx"
	"scene/exchange/shape/ShapesTest.cxx"
	"scene/graph/GraphTest.cxx"
	"scene/graph/ThreadsTest.cxx"
	"scene/look/ImportedTest.cxx"
	"script/ArgumentsTest.cxx"
	"script/TextTest.cxx"
	"script/DeclarationsTest.cxx"
	"view/GlyphsTest.cxx"
	"view/BonesTest.cxx"
	"view/WireframeVisitorTest.cxx"
	"render/FigureLookTest.cxx"
	"render/RIBExportVisitorTest.cxx"
	"render/SceneTranslatorTest.cxx"
	"render/MaterialsTest.cxx"
	"render/PatternReferenceTest.cxx"
	"render/RobotTest.cxx"
	"store/LayersTest.cxx"
	"store/PathsTest.cxx"
	"store/ProjectTest.cxx"
	"store/codec/CodecTest.cxx"
	"store/internal/BlendsTest.cxx"
	"store/internal/ConstraintsTest.cxx"
	"store/internal/DeformersTest.cxx"
	"store/internal/FiguresTest.cxx"
	"store/internal/LatticesTest.cxx"
	"store/FlatJointsTest.cxx"
	"store/JointsTest.cxx"
	"store/internal/MaterialsTest.cxx"
	"store/internal/SkinsTest.cxx"
	"store/internal/WrapsTest.cxx"
	"store/WeightsTest.cxx"
	"store/SceneTest.cxx"
	"store/SceneChangesTest.cxx"
	"store/SceneFailuresTest.cxx"
	"store/SceneVersionsTest.cxx"
	"command/AttributeTest.cxx"
	"command/ModellingTest.cxx"

	"document/ArmFilesTest.cxx"
	"document/CatFilesTest.cxx"
	"document/CharacterFilesTest.cxx"
	"document/DocumentTest.cxx"
	"document/ExportFiguresTest.cxx"
	"document/FiguresTest.cxx"
	"document/ImportFiguresTest.cxx"
	"document/PaintedAgainTest.cxx"
	"document/PaintedFigureTest.cxx"
	"document/ImportMaterialsTest.cxx"
	"document/LamplighterFilesTest.cxx"
	"document/RobinFilesTest.cxx"
	"document/RobotFilesTest.cxx"
	"document/SleeveFilesTest.cxx"
	"document/TexturesTest.cxx"

	"control/PlaybackTest.cxx"
	"control/chrome/PointerTest.cxx"
	"control/chrome/AreaChromeTest.cxx"
	"control/chrome/CameraMenuTest.cxx"
	"control/CommandSearchTest.cxx"
	"control/IconSheetTest.cxx"
	"control/chrome/DividerHintTest.cxx"
	"control/chrome/NoticesTest.cxx"
	"control/OutlinerTest.cxx"
	"control/constraint/PropertiesTest.cxx"
	"control/deform/OutlinerTest.cxx"
	"control/deform/PropertiesTest.cxx"
	"control/figure/OutlinerTest.cxx"
	"control/rig/FigureSectionsTest.cxx"
	"control/rig/JointRowsTest.cxx"
	"control/rig/OutlinerTest.cxx"
	"control/rig/Pane.h"
	"control/rig/SectionsTest.cxx"
	"control/rig/SkinRowsTest.cxx"
	"control/figure/OrderPanelTest.cxx"
	"control/figure/PropertiesTest.cxx"
	"control/PanelsTest.cxx"
	"selection/ChosenSlotsTest.cxx"
	"control/PropertiesEditorTest.cxx"
	"control/TimelineEditorTest.cxx"
	"control/GraphEditorTest.cxx"
	"control/ConsoleEditorTest.cxx"
	"app/CommandSetTest.cxx"
	"app/CommandTableTest.cxx"
	"app/MaterialCommandsTest.cxx"
	"app/constraint/ConstraintCommandsTest.cxx"
	"app/deform/BlendCommandsTest.cxx"
	"app/deform/DeformerCommandsTest.cxx"
	"app/deform/LatticeCommandsTest.cxx"
	"app/deform/SkinCommandsTest.cxx"
	"app/deform/WrapCommandsTest.cxx"
	"app/rig/BrushCommandsTest.cxx"
	"app/rig/ChainCommandsTest.cxx"
	"app/rig/FigureCommandsTest.cxx"
	"app/rig/FigureViewTest.cxx"
	"app/rig/FigureWeightCommandsTest.cxx"
	"app/rig/OrderCommandsTest.cxx"
	"app/rig/SlotEditsTest.cxx"
	"app/rig/ImageCommandsTest.cxx"
	"app/rig/JointCommandsTest.cxx"
	"app/rig/MeshCommandsTest.cxx"
	"app/rig/MeshPartsTest.cxx"
	"app/rig/WeightCommandsTest.cxx"
	"app/project/FileChoiceTest.cxx"
	"app/project/FilesTest.cxx"
	"app/ScriptingTest.cxx"
	"app/PlacesTest.cxx"
	"app/project/WorkspaceSwitcherTest.cxx"
	"control/RenderSettingsEditorTest.cxx"
	"control/shading/MaterialEditorTest.cxx"
	"control/shading/MaterialsPanelTest.cxx"
	"control/shading/PatternEditorTest.cxx"
	"control/RenderViewTest.cxx"
	"control/chrome/StatusBarTest.cxx"
	"control/chrome/TopBarTest.cxx"
	"control/WorkspacesTest.cxx"

	"command/StackTest.cxx"
	"command/GroupTest.cxx"
	"command/ParentTest.cxx"
	"command/DuplicateTest.cxx"
	"command/RemoveTest.cxx"
	"command/chain/FlatChainTest.cxx"
	"command/PosedTest.cxx"
	"command/constraint/ChangeTest.cxx"
	"command/constraint/CopiesTest.cxx"
	"command/constraint/MakeTest.cxx"
	"command/figure/MeshEditTest.cxx"
	"command/figure/MeshesTest.cxx"
	"command/figure/MeshTraceTest.cxx"
	"command/figure/OrderTest.cxx"
	"command/figure/OutlinesTest.cxx"
	"command/figure/RegionsTest.cxx"
	"command/figure/SkinsTest.cxx"
	"command/figure/SlotsTest.cxx"
	"command/figure/WeldTest.cxx"
	"command/figure/WholeTest.cxx"
	"command/image/ImageTest.cxx"
	"command/ShowTest.cxx"
	"command/keys/KeyTest.cxx"
	"command/keys/KeyedTest.cxx"
	"command/keys/KeysTest.cxx"
	"command/keys/TimelineTest.cxx"
	"command/SettingsTest.cxx"
	"command/UnitsTest.cxx"
	"command/MaterialTest.cxx"
	"command/ReorderTest.cxx"
	"command/PlaceTest.cxx"
	"command/rig/FlatJointTest.cxx"
	"command/rig/RestTest.cxx"
	"command/blend/BlendTest.cxx"
	"command/skin/AutomaticTest.cxx"
	"command/skin/SkinTest.cxx"
	"command/weight/FigureWeightsTest.cxx"
	"command/weight/PaintTest.cxx"
	"command/weight/WeightsTest.cxx"

	"render/DelegateTest.cxx"
	"render/BatchTest.cxx"
	"render/CatTest.cxx"
	"render/FigureExportTest.cxx"
	"render/FigurePicturesTest.cxx"
	"render/FigureRenderTest.cxx"
	"render/PaintedFigureTest.cxx"
	"render/FigureStageTest.cxx"

	"tool/CameraControlTest.cxx"
	"tool/CameraLockTest.cxx"
	"tool/FigureBrushTest.cxx"
	"tool/FigureMeshTest.cxx"
	"tool/FigurePickTest.cxx"
	"tool/JointDrawTest.cxx"
	"tool/MeshEditTest.cxx"
	"tool/PickerTest.cxx"
	"tool/LatticeTest.cxx"
	"tool/SelectTest.cxx"
	"tool/RouterTest.cxx"
	"tool/RoundingTest.cxx"
	"tool/TransformTest.cxx"
	"tool/WeightBrushTest.cxx"

	"manipulator/FlatJointTest.cxx"
	"manipulator/ManipulatorTest.cxx"
	"manipulator/TargetTest.cxx"

	"../../api/interchange/usd/tests/Validate.h" "../../api/interchange/usd/tests/Validate.cxx")

# ExportTest writes a scene as glTF into written, which the glTF validator then checks.
v3d_validate_gltf(vertical3d)

target_link_libraries(v3dtest_vertical3d PRIVATE
	v3dlib_editor
	v3dlib_animation
	v3dlib_asset
	v3dlib_brep
	v3dlib_colour
	v3dlib_curve
	v3dlib_database
	v3dlib_engine
	v3dlib_event
	v3dlib_image
	v3dlib_image_production
	v3dlib_interchange
	v3dlib_interchange_gltf
	v3dlib_interchange_usd
	v3dlib_log
	v3dlib_material
	v3dlib_material_materialx
	v3dlib_material_textures
	v3dlib_moya
	v3dlib_render
	v3dlib_rib
	v3dlib_type
	v3dlib_ui
	Imath::Imath
	OpenEXR::OpenEXR)

# ImportSkinTest holds an imported skin to the skeleton a game loads, and to what OpenUSD itself
# makes of the stage. Under GCC, OpenUSD's headers include libstdc++'s deprecated <ext/hash_set>,
# whose #warning would stop the build
target_link_libraries(v3dtest_vertical3d PRIVATE v3dlib_asset_media v3dlib_model gf sdf usd usdGeom usdSkel vt)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	target_compile_options(v3dtest_vertical3d PRIVATE "-Wno-deprecated")
endif()

# the cases of figures written to USD hold the stage to OpenUSD's validators, as the interchange
# library's own cases do
target_link_libraries(v3dtest_vertical3d PRIVATE plug tf usdValidation usdGeomValidators usdLuxValidators usdShadeValidators usdSkelValidators usdUtilsValidators)
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_USD_SHADERS="$<TARGET_FILE_DIR:usd>/../plugin/usd/usdShaders/resources"
	V3D_MATERIALX_LIBRARIES="${MATERIALX_STDLIB_DIR}")

# the pattern case renders moya's reference scenes and compares them with moya's committed
# renders, both read where they are kept
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_MOYA_FIXTURES="${V3D_ROOT}/moya/tests/data")

# the batch cases run moya.exe where the build puts it, beside the libraries it loads
add_dependencies(v3dtest_vertical3d moya)
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_MOYA="$<TARGET_FILE:moya>")

# the headless cases run the headless program where the build puts it, beside the editor, its
# data and the moya.exe a batch runs
add_dependencies(v3dtest_vertical3d vertical3d-headless)
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_HEADLESS="$<TARGET_FILE:vertical3d-headless>")

# the cases of the arm and sleeve examples read them and their images where they are kept
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_EXAMPLES="${CMAKE_CURRENT_SOURCE_DIR}/../data/scripts/examples")

# the diorama demo places the robot example's glTF export, and the robot case holds that file
# to what the example exports now
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_DIORAMA_ROBOT="${CMAKE_SOURCE_DIR}/demos/diorama/data/models/robot.glb")
# it places the cat example's export too, which the cat case holds in the same way
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_DIORAMA_CAT="${CMAKE_SOURCE_DIR}/demos/diorama/data/models/cat.glb")

# make_blender_robot.py writes blender_robot.glb and blender_robot.usda in Blender, from the
# robot's two exports: the diorama's robot.glb and robot.usda beside the script
v3d_copy_directory(v3dtest_vertical3d fixtures "${CMAKE_CURRENT_SOURCE_DIR}/fixtures" "fixtures")

# the delegate's cases render through moya's CPU device, which loads its libraries from beside
# the suite, and read materials against MaterialX's standard libraries, which it finds there too
v3d_moya_cpu_libraries(v3dtest_vertical3d)
v3d_moya_materialx_libraries(v3dtest_vertical3d)

# built with a GPU back end, the delegate's cases asked of the GPU render on it through the back
# end's library beside the suite
if(V3D_MOYA_CUDA)
	v3d_moya_cuda_libraries(v3dtest_vertical3d)
endif()
if(V3D_MOYA_HIP)
	v3d_moya_hip_libraries(v3dtest_vertical3d)
endif()

# the import cases read the interchange suite's fixtures where they are kept
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_INTERCHANGE_DATA="${V3D_ROOT}/api/interchange/tests/data"
	V3D_RIG_DATA="${V3D_ROOT}/api/asset/tests/data/rigs")

# the cases of painted figures read the layered files of the image production suite
set(V3D_PAINTED_DATA "${V3D_ROOT}/api/image/production/tests/data/layers")
target_compile_definitions(v3dtest_vertical3d PRIVATE V3D_PAINTED_DATA="${V3D_PAINTED_DATA}")

v3d_copy_data(v3dtest_vertical3d app "${CMAKE_CURRENT_SOURCE_DIR}/../data")
v3d_copy_usd_plugins(v3dtest_vertical3d)

# The cases that draw on a device: the shaded pass, the figures and a rendered view, through
# the render device suite's headless device. Where there is no device the binary exits with 77,
# which ctest reports as a skip.
v3d_add_test(vertical3d_device
	"device/TestMain.cxx"
	"device/ArmPictureTest.cxx"
	"device/FigurePassTest.cxx"
	"device/PaintedFigureTest.cxx"
	"device/RenderedViewTest.cxx"
	"device/RobinPictureTest.cxx"
	"device/ShadedPassTest.cxx"
	"device/SleevePictureTest.cxx"
	"support/CutOut.h"
	"support/figure/Arm.h"
	"support/figure/Example.h"
	"support/figure/Fan.h"
	"support/figure/Painted.h"
	"support/figure/Sleeve.h"
	"support/Deformers.h"

	"../../api/render/tests/device/support/Headless.cpp")

target_link_libraries(v3dtest_vertical3d_device PRIVATE
	v3dlib_editor
	v3dlib_animation
	v3dlib_asset
	v3dlib_brep
	v3dlib_image
	v3dlib_log
	v3dlib_material
	v3dlib_render
	v3dlib_type)
target_compile_definitions(v3dtest_vertical3d_device PRIVATE V3D_PAINTED_DATA="${V3D_PAINTED_DATA}")

# the cases of the arm, robin and sleeve examples run each with the headless program, on the files
# kept beside it
add_dependencies(v3dtest_vertical3d_device vertical3d-headless)
target_compile_definitions(v3dtest_vertical3d_device PRIVATE V3D_HEADLESS="$<TARGET_FILE:vertical3d-headless>"
	V3D_EXAMPLES="${CMAKE_CURRENT_SOURCE_DIR}/../data/scripts/examples")
set_tests_properties(vertical3d_device PROPERTIES SKIP_RETURN_CODE 77)

# The panels' cases measure through the ui suite's monospaced fixture face.
v3d_copy_directory(v3dtest_vertical3d fonts "${CMAKE_SOURCE_DIR}/api/ui/tests/fonts" "fonts")
