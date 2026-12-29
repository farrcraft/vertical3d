# The editor's sources, built once, so the executable and its suites link one copy of them
# rather than each compiling their own.
add_library("v3dlib_editor"
	"src/Controller.h" "src/Controller.cxx"
	"src/PanelSet.h" "src/PanelSet.cxx"
	"src/Windows.h" "src/Windows.cxx"

	"src/app/AreaCommands.h" "src/app/AreaCommands.cxx"
	"src/app/CommandSet.h" "src/app/CommandSet.cxx"
	"src/app/CommandTable.h" "src/app/CommandTable.cxx"
	"src/app/deform/BlendCommands.h" "src/app/deform/BlendCommands.cxx"
	"src/app/deform/DeformerCommands.h" "src/app/deform/DeformerCommands.cxx"
	"src/app/deform/LatticeCommands.h" "src/app/deform/LatticeCommands.cxx"
	"src/app/deform/SkinCommands.h" "src/app/deform/SkinCommands.cxx"
	"src/app/rig/FigureCommands.h" "src/app/rig/FigureCommands.cxx"
	"src/app/rig/FigureParts.h" "src/app/rig/FigureParts.cxx"
	"src/app/rig/FigureSkinCommands.h" "src/app/rig/FigureSkinCommands.cxx"
	"src/app/rig/JointCommands.h" "src/app/rig/JointCommands.cxx"
	"src/app/rig/MeshCommands.h" "src/app/rig/MeshCommands.cxx"
	"src/app/rig/OutlineCommands.h" "src/app/rig/OutlineCommands.cxx"
	"src/app/rig/OrderCommands.h" "src/app/rig/OrderCommands.cxx"
	"src/app/rig/BrushCommands.h" "src/app/rig/BrushCommands.cxx"
	"src/app/rig/WeightCommands.h" "src/app/rig/WeightCommands.cxx"
	"src/app/EditCommands.h" "src/app/EditCommands.cxx"
	"src/app/MaterialCommands.h" "src/app/MaterialCommands.cxx"
	"src/app/MaterialInputs.h" "src/app/MaterialInputs.cxx"
	"src/app/project/FileChoice.h" "src/app/project/FileChoice.cxx"
	"src/HeadlessRun.h" "src/HeadlessRun.cxx"
	"src/app/PlaybackCommands.h" "src/app/PlaybackCommands.cxx"
	"src/app/Places.h" "src/app/Places.cxx"
	"src/app/project/Files.h" "src/app/project/Files.cxx"
	"src/app/RenderCommands.h" "src/app/RenderCommands.cxx"
	"src/app/Reporter.h" "src/app/Reporter.cxx"
	"src/app/Scripting.h" "src/app/Scripting.cxx"
	"src/app/Subjects.h" "src/app/Subjects.cxx"
	"src/app/ToolCommands.h" "src/app/ToolCommands.cxx"
	"src/app/Tools.h" "src/app/Tools.cxx"
	"src/app/ViewCommands.h" "src/app/ViewCommands.cxx"
	"src/app/project/WorkspaceSwitcher.h" "src/app/project/WorkspaceSwitcher.cxx"
	"src/Renderer.h" "src/Renderer.cxx"

	"src/document/Document.h" "src/document/Document.cxx"
	"src/document/Figures.cxx"
	"src/document/Joints.cxx"
	"src/document/Blends.cxx"
	"src/document/Lattices.cxx"
	"src/document/Parts.cxx"
	"src/document/Skins.cxx"
	"src/document/Weights.cxx"
	"src/document/Outcome.h"
	"src/document/Counted.h" "src/document/Counted.cxx"
	"src/document/HeldImages.h" "src/document/HeldImages.cxx"

	"src/control/Playback.h" "src/control/Playback.cxx"
	"src/control/chrome/Area.h" "src/control/chrome/Area.cxx"
	"src/control/chrome/CameraMenu.h" "src/control/chrome/CameraMenu.cxx"
	"src/control/CommandSearch.h" "src/control/CommandSearch.cxx"
	"src/control/ConsoleEditor.h" "src/control/ConsoleEditor.cxx"
	"src/control/IconSheet.h" "src/control/IconSheet.cxx"
	"src/control/chrome/DividerHint.h" "src/control/chrome/DividerHint.cxx"
	"src/control/chrome/Notices.h" "src/control/chrome/Notices.cxx"
	"src/control/Outliner.h" "src/control/Outliner.cxx"
	"src/control/Panel.h"
	"src/control/Panels.h" "src/control/Panels.cxx"
	"src/control/chrome/Pointer.h" "src/control/chrome/Pointer.cxx"
	"src/control/PropertiesEditor.h" "src/control/PropertiesEditor.cxx"
	"src/control/TimelineEditor.h" "src/control/TimelineEditor.cxx"
	"src/control/figure/Edits.h" "src/control/figure/Edits.cxx"
	"src/control/figure/LiveChange.h" "src/control/figure/LiveChange.cxx"
	"src/control/figure/order/OrderPanel.h" "src/control/figure/order/OrderPanel.cxx"
	"src/control/figure/order/Row.h"
	"src/control/figure/order/Rows.h" "src/control/figure/order/Rows.cxx"
	"src/control/figure/order/SetupOrder.h" "src/control/figure/order/SetupOrder.cxx"
	"src/control/figure/order/Source.h"
	"src/control/figure/properties/AttachmentRows.h" "src/control/figure/properties/AttachmentRows.cxx"
	"src/control/figure/properties/ItemRows.h" "src/control/figure/properties/ItemRows.cxx"
	"src/control/figure/properties/Parts.h"
	"src/control/figure/properties/Sections.h" "src/control/figure/properties/Sections.cxx"
	"src/control/figure/properties/SlotRows.h" "src/control/figure/properties/SlotRows.cxx"
	"src/control/figure/properties/Widgets.h" "src/control/figure/properties/Widgets.cxx"
	"src/control/figure/Record.h"
	"src/control/figure/Records.h" "src/control/figure/Records.cxx"
	"src/control/figure/RowPress.h" "src/control/figure/RowPress.cxx"
	"src/control/GraphEditor.h" "src/control/GraphEditor.cxx"
	"src/control/RenderSettingsEditor.h" "src/control/RenderSettingsEditor.cxx"
	"src/control/shading/InputEdit.h" "src/control/shading/InputEdit.cxx"
	"src/control/shading/InputRows.h" "src/control/shading/InputRows.cxx"
	"src/control/shading/InputWidgets.h" "src/control/shading/InputWidgets.cxx"
	"src/control/shading/PatternEditor.h" "src/control/shading/PatternEditor.cxx"
	"src/control/shading/PatternGraph.h" "src/control/shading/PatternGraph.cxx"
	"src/control/shading/PatternList.h" "src/control/shading/PatternList.cxx"
	"src/control/shading/MaterialEditor.h" "src/control/shading/MaterialEditor.cxx"
	"src/control/shading/MaterialsPanel.h" "src/control/shading/MaterialsPanel.cxx"
	"src/control/shading/NameField.h" "src/control/shading/NameField.cxx"
	"src/control/RenderView.h" "src/control/RenderView.cxx"
	"src/control/chrome/StatusBar.h" "src/control/chrome/StatusBar.cxx"
	"src/control/chrome/Status.h"
	"src/control/Text.h" "src/control/Text.cxx"
	"src/control/chrome/TopBar.h" "src/control/chrome/TopBar.cxx"
	"src/control/Workspaces.h" "src/control/Workspaces.cxx"

	"src/view/AreaLayout.h" "src/view/AreaLayout.cxx"
	"src/view/AreaViews.h" "src/view/AreaViews.cxx"
	"src/view/RenderedViews.h" "src/view/RenderedViews.cxx"
	"src/view/frame/AreaFrame.h" "src/view/frame/AreaFrame.cxx"
	"src/view/frame/Band.h"
	"src/view/frame/Look.h"
	"src/view/AxisEnd.h"
	"src/view/OverlayLook.h"
	"src/view/OverlayMetrics.h" "src/view/OverlayMetrics.cxx"
	"src/view/ViewOverlay.h" "src/view/ViewOverlay.cxx"
	"src/view/ViewPort.h" "src/view/ViewPort.cxx"
	"src/view/Through.h" "src/view/Through.cxx"
	"src/view/ConstructionPlane.h" "src/view/ConstructionPlane.cxx"
	"src/view/Shading.h" "src/view/Shading.cxx"
	"src/view/ShadedPass.h" "src/view/ShadedPass.cxx"
	"src/view/figure/Depth.h" "src/view/figure/Depth.cxx"
	"src/view/figure/Facing.h" "src/view/figure/Facing.cxx"
	"src/view/figure/Figures.h" "src/view/figure/Figures.cxx"
	"src/view/figure/Hit.h" "src/view/figure/Hit.cxx"
	"src/view/figure/Images.h" "src/view/figure/Images.cxx"
	"src/view/figure/Outline.h" "src/view/figure/Outline.cxx"
	"src/view/figure/Pass.h" "src/view/figure/Pass.cxx"
	"src/view/figure/Posed.h" "src/view/figure/Posed.cxx"
	"src/view/figure/Traced.h" "src/view/figure/Traced.cxx"

	"src/scene/item/Item.h" "src/scene/item/Item.cxx"
	"src/scene/item/Copy.h" "src/scene/item/Copy.cxx"
	"src/scene/item/Mesh.h" "src/scene/item/Mesh.cxx"
	"src/scene/item/Components.h" "src/scene/item/Components.cxx"
	"src/scene/item/Camera.h" "src/scene/item/Camera.cxx"
	"src/scene/item/Light.h" "src/scene/item/Light.cxx"
	"src/scene/item/Group.h" "src/scene/item/Group.cxx"
	"src/scene/item/Bone.h" "src/scene/item/Bone.cxx"
	"src/scene/item/flat/Attachment.h" "src/scene/item/flat/Attachment.cxx"
	"src/scene/item/flat/Binds.h" "src/scene/item/flat/Binds.cxx"
	"src/scene/item/flat/Blend.h" "src/scene/item/flat/Blend.cxx"
	"src/scene/item/flat/Figure.h" "src/scene/item/flat/Figure.cxx"
	"src/scene/item/flat/Inherit.h" "src/scene/item/flat/Inherit.cxx"
	"src/scene/item/flat/Joint.h" "src/scene/item/flat/Joint.cxx"
	"src/scene/item/flat/LinkedMesh.h" "src/scene/item/flat/LinkedMesh.cxx"
	"src/scene/item/flat/Mesh.h" "src/scene/item/flat/Mesh.cxx"
	"src/scene/item/flat/Placement.h" "src/scene/item/flat/Placement.cxx"
	"src/scene/item/flat/Pose.h"
	"src/scene/item/flat/Region.h" "src/scene/item/flat/Region.cxx"
	"src/scene/item/flat/Setup.h" "src/scene/item/flat/Setup.cxx"
	"src/scene/item/flat/Skin.h"
	"src/scene/item/flat/Slot.h"
	"src/scene/item/flat/SlotSet.h"
	"src/scene/item/flat/outline/BoundingBox.h"
	"src/scene/item/flat/outline/Clipping.h"
	"src/scene/item/flat/outline/Grip.h"
	"src/scene/item/flat/outline/Parts.h" "src/scene/item/flat/outline/Parts.cxx"
	"src/scene/item/flat/outline/Path.h" "src/scene/item/flat/outline/Path.cxx"
	"src/scene/item/flat/outline/Point.h"
	"src/scene/item/flat/outline/Polygon.h" "src/scene/item/flat/outline/Polygon.cxx"
	"src/scene/item/flat/outline/Spot.h"
	"src/scene/game/Difference.h"
	"src/scene/game/Shapes.h" "src/scene/game/Shapes.cxx"
	"src/scene/game/Source.h" "src/scene/game/Source.cxx"
	"src/scene/game/Translation.h" "src/scene/game/Translation.cxx"
	"src/scene/figure/Among.h"
	"src/scene/figure/Look.h" "src/scene/figure/Look.cxx"
	"src/scene/figure/Paint.h" "src/scene/figure/Paint.cxx"
	"src/scene/figure/Places.h" "src/scene/figure/Places.cxx"
	"src/scene/figure/Rigs.h" "src/scene/figure/Rigs.cxx"
	"src/scene/figure/Shape.h" "src/scene/figure/Shape.cxx"
	"src/scene/figure/Shown.h"
	"src/scene/figure/Source.h" "src/scene/figure/Source.cxx"
	"src/scene/figure/Surface.h"
	"src/scene/figure/Surfaces.h" "src/scene/figure/Surfaces.cxx"
	"src/scene/figure/Translation.h" "src/scene/figure/Translation.cxx"
	"src/scene/image/Area.h"
	"src/scene/image/File.h" "src/scene/image/File.cxx"
	"src/scene/image/Part.h"
	"src/scene/item/Joint.h" "src/scene/item/Joint.cxx"
	"src/scene/item/lattice/Cage.h" "src/scene/item/lattice/Cage.cxx"
	"src/scene/item/lattice/Lattice.h" "src/scene/item/lattice/Lattice.cxx"
	"src/scene/item/Curve.h" "src/scene/item/Curve.cxx"
	"src/scene/item/CurveParts.h" "src/scene/item/CurveParts.cxx"
	"src/scene/item/Parts.h" "src/scene/item/Parts.cxx"
	"src/scene/item/CurveHandle.h"
	"src/scene/item/CurvePoint.h"
	"src/scene/exchange/Import.h" "src/scene/exchange/Import.cxx"
	"src/scene/exchange/Into.h"
	"src/scene/exchange/Importer.h" "src/scene/exchange/Importer.cxx"
	"src/scene/look/Choices.h"
	"src/scene/look/EachInput.h" "src/scene/look/EachInput.cxx"
	"src/scene/look/Imported.h" "src/scene/look/Imported.cxx"
	"src/scene/look/Libraries.h" "src/scene/look/Libraries.cxx"
	"src/scene/exchange/Baking.h"
	"src/scene/exchange/Bending.h" "src/scene/exchange/Bending.cxx"
	"src/scene/exchange/Corners.h" "src/scene/exchange/Corners.cxx"
	"src/scene/exchange/Deformation.h" "src/scene/exchange/Deformation.cxx"
	"src/scene/exchange/Deformed.h"
	"src/scene/exchange/Export.h" "src/scene/exchange/Export.cxx"
	"src/scene/exchange/Exporter.h" "src/scene/exchange/Exporter.cxx"
	"src/scene/exchange/Fit.h" "src/scene/exchange/Fit.cxx"
	"src/scene/exchange/Joints.h" "src/scene/exchange/Joints.cxx"
	"src/scene/exchange/Keys.h" "src/scene/exchange/Keys.cxx"
	"src/scene/exchange/Skinned.h" "src/scene/exchange/Skinned.cxx"
	"src/scene/exchange/Skins.h" "src/scene/exchange/Skins.cxx"
	"src/scene/exchange/shape/Beneath.h" "src/scene/exchange/shape/Beneath.cxx"
	"src/scene/exchange/shape/Shapes.h" "src/scene/exchange/shape/Shapes.cxx"
	"src/scene/exchange/shape/Weld.h" "src/scene/exchange/shape/Weld.cxx"
	"src/scene/exchange/shape/Written.h" "src/scene/exchange/shape/Written.cxx"
	"src/scene/evaluation/Evaluation.h" "src/scene/evaluation/Evaluation.cxx"
	"src/scene/evaluation/Evaluator.h" "src/scene/evaluation/Evaluator.cxx"
	"src/scene/evaluation/Placed.h" "src/scene/evaluation/Placed.cxx"
	"src/scene/evaluation/Shape.h"
	"src/scene/deform/Blend.h" "src/scene/deform/Blend.cxx"
	"src/scene/deform/Blended.h" "src/scene/deform/Blended.cxx"
	"src/scene/deform/Deformer.h"
	"src/scene/deform/Lattice.h" "src/scene/deform/Lattice.cxx"
	"src/scene/deform/Kind.h" "src/scene/deform/Kind.cxx"
	"src/scene/deform/Kinds.h" "src/scene/deform/Kinds.cxx"
	"src/scene/deform/Motion.h"
	"src/scene/deform/Points.h" "src/scene/deform/Points.cxx"
	"src/scene/deform/Reference.h"
	"src/scene/deform/Skin.h" "src/scene/deform/Skin.cxx"
	"src/scene/deform/Skinning.h" "src/scene/deform/Skinning.cxx"
	"src/scene/deform/Split.h" "src/scene/deform/Split.cxx"
	"src/scene/deform/Stack.h" "src/scene/deform/Stack.cxx"
	"src/scene/deform/Targets.h" "src/scene/deform/Targets.cxx"
	"src/scene/Properties.h" "src/scene/Properties.cxx"
	"src/scene/RenderSettings.h"
	"src/scene/Figures.h" "src/scene/Figures.cxx"
	"src/scene/Slots.h" "src/scene/Slots.cxx"
	"src/scene/Images.cxx"
	"src/scene/RigNames.h" "src/scene/RigNames.cxx"
	"src/scene/Timeline.h"
	"src/scene/CurveKey.h"
	"src/scene/FrameKey.h"
	"src/scene/Units.h" "src/scene/Units.cxx"
	"src/scene/Scene.h" "src/scene/Scene.cxx"
	"src/scene/graph/Cache.h" "src/scene/graph/Cache.cxx"
	"src/scene/graph/Declaration.h"
	"src/scene/graph/Graph.h" "src/scene/graph/Graph.cxx"
	"src/scene/graph/Input.h"
	"src/scene/graph/Name.h" "src/scene/graph/Name.cxx"
	"src/scene/graph/Node.h" "src/scene/graph/Node.cxx"
	"src/scene/graph/Pool.h" "src/scene/graph/Pool.cxx"
	"src/scene/graph/Reads.h" "src/scene/graph/Reads.cxx"
	"src/scene/graph/Value.h"
	"src/scene/graph/Work.h" "src/scene/graph/Work.cxx"
	"src/scene/node/PlacedNode.h" "src/scene/node/PlacedNode.cxx"
	"src/scene/node/PoseNode.h" "src/scene/node/PoseNode.cxx"
	"src/scene/node/ShapeNode.h" "src/scene/node/ShapeNode.cxx"
	"src/scene/node/StackNode.h" "src/scene/node/StackNode.cxx"
	"src/script/Arguments.h" "src/script/Arguments.cxx"
	"src/script/Parameter.h"
	"src/script/Declarations.h" "src/script/Declarations.cxx"
	"src/script/Journal.h" "src/script/Journal.cxx"
	"src/script/Text.h" "src/script/Text.cxx"

	"src/scene/Visitor.h"
	"src/scene/item/CreateItem.h" "src/scene/item/CreateItem.cxx"
	"src/view/Glyphs.h" "src/view/Glyphs.cxx"
	"src/view/Picture.h"
	"src/view/bone/Figure.h" "src/view/bone/Figure.cxx"
	"src/view/bone/Figures.h" "src/view/bone/Figures.cxx"
	"src/view/game/Readout.h" "src/view/game/Readout.cxx"
	"src/view/weight/Cursor.h" "src/view/weight/Cursor.cxx"
	"src/view/weight/Marks.h" "src/view/weight/Marks.cxx"
	"src/view/weight/Shown.h" "src/view/weight/Shown.cxx"
	"src/view/WireframeVisitor.h" "src/view/WireframeVisitor.cxx"
	"src/render/Aim.h" "src/render/Aim.cxx"
	"src/render/Layers.h" "src/render/Layers.cxx"
	"src/render/Looks.h" "src/render/Looks.cxx"
	"src/render/Networks.h" "src/render/Networks.cxx"
	"src/render/RIBExportVisitor.h" "src/render/RIBExportVisitor.cxx"
	"src/render/Runs.h" "src/render/Runs.cxx"
	"src/render/SceneTranslator.h" "src/render/SceneTranslator.cxx"
	"src/render/DisplayColours.h" "src/render/DisplayColours.cxx"
	"src/render/Triangles.h" "src/render/Triangles.cxx" "src/render/Varying.h"
	"src/store/Project.h" "src/store/Project.cxx"
	"src/store/Scene.h" "src/store/Scene.cxx"
	"src/store/internal/Deformers.h" "src/store/internal/Deformers.cxx"
	"src/store/internal/Figures.h" "src/store/internal/Figures.cxx"
	"src/store/internal/Geometries.h" "src/store/internal/Geometries.cxx"
	"src/store/internal/Images.h" "src/store/internal/Images.cxx"
	"src/store/internal/Loaded.h"
	"src/store/internal/Inserts.h"
	"src/store/internal/Materials.h" "src/store/internal/Materials.cxx"
	"src/store/internal/Migrations.h" "src/store/internal/Migrations.cxx"
	"src/store/internal/Writes.h"
	"src/store/Bytes.h" "src/store/Bytes.cxx"
	"src/store/Blob.h"
	"src/store/Cursor.h" "src/store/Cursor.cxx"
	"src/store/Payload.h" "src/store/Payload.cxx"
	"src/store/Paths.h" "src/store/Paths.cxx"
	"src/store/codec/Codec.h" "src/store/codec/Codec.cxx"
	"src/store/Records.h" "src/store/Records.cxx"
	"src/store/Buffer.h"
	"src/store/codec/MeshCodec.h" "src/store/codec/MeshCodec.cxx"
	"src/store/codec/MaterialCodec.h" "src/store/codec/MaterialCodec.cxx"
	"src/store/codec/CameraCodec.h" "src/store/codec/CameraCodec.cxx"
	"src/store/codec/LightCodec.h" "src/store/codec/LightCodec.cxx"
	"src/store/codec/GroupCodec.h" "src/store/codec/GroupCodec.cxx"
	"src/store/codec/CurveCodec.h" "src/store/codec/CurveCodec.cxx"
	"src/store/codec/FigureCodec.h" "src/store/codec/FigureCodec.cxx"
	"src/store/codec/FlatJointCodec.h" "src/store/codec/FlatJointCodec.cxx"
	"src/store/codec/JointCodec.h" "src/store/codec/JointCodec.cxx"
	"src/store/codec/LatticeCodec.h" "src/store/codec/LatticeCodec.cxx"
	"src/command/Modelling.h" "src/command/Modelling.cxx"
	"src/command/Attribute.h" "src/command/Attribute.cxx"

	"src/render/Batch.h" "src/render/Batch.cxx"
	"src/render/Delegate.h" "src/render/Delegate.cxx"
	"src/render/MoyaDelegate.h" "src/render/MoyaDelegate.cxx"
	"src/render/Process.h" "src/render/Process.cxx"
	"src/render/Shot.h" "src/render/Shot.cxx"

	"src/command/Command.h"
	"src/command/Stack.h" "src/command/Stack.cxx"
	"src/command/Create.h" "src/command/Create.cxx"
	"src/command/Deform.h" "src/command/Deform.cxx"
	"src/command/Edit.h" "src/command/Edit.cxx"
	"src/command/Copied.h"
	"src/command/Duplicate.h" "src/command/Duplicate.cxx"
	"src/command/Together.h" "src/command/Together.cxx"
	"src/command/figure/bone/Length.h" "src/command/figure/bone/Length.cxx"
	"src/command/figure/Change.h" "src/command/figure/Change.cxx"
	"src/command/figure/Held.h" "src/command/figure/Held.cxx"
	"src/command/figure/Linking.h"
	"src/command/figure/Meshes.h" "src/command/figure/Meshes.cxx"
	"src/command/figure/Named.h"
	"src/command/figure/Outlines.h" "src/command/figure/Outlines.cxx"
	"src/command/figure/order/Order.h" "src/command/figure/order/Order.cxx"
	"src/command/figure/outline/Drawing.h"
	"src/command/figure/outline/Ending.h"
	"src/command/figure/outline/Following.h"
	"src/command/figure/Picture.h"
	"src/command/figure/Records.h" "src/command/figure/Records.cxx"
	"src/command/lattice/Bend.h" "src/command/lattice/Bend.cxx"
	"src/command/lattice/Change.h" "src/command/lattice/Change.cxx"
	"src/command/lattice/Held.h" "src/command/lattice/Held.cxx"
	"src/command/lattice/Reshape.h" "src/command/lattice/Reshape.cxx"
	"src/command/figure/Skins.h" "src/command/figure/Skins.cxx"
	"src/command/figure/Regions.h" "src/command/figure/Regions.cxx"
	"src/command/figure/Showing.h"
	"src/command/figure/Slots.h" "src/command/figure/Slots.cxx"
	"src/command/figure/Standing.h"
	"src/command/figure/Tracing.h"
	"src/command/figure/Weighing.h"
	"src/command/Insert.h" "src/command/Insert.cxx"
	"src/command/Remove.h" "src/command/Remove.cxx"
	"src/command/Group.h" "src/command/Group.cxx"
	"src/command/Parent.h" "src/command/Parent.cxx"
	"src/command/Show.h" "src/command/Show.cxx"
	"src/command/Import.h" "src/command/Import.cxx"
	"src/command/Key.h" "src/command/Key.cxx"
	"src/command/Timeline.h" "src/command/Timeline.cxx"
	"src/command/Keys.h" "src/command/Keys.cxx"
	"src/command/Keyed.h" "src/command/Keyed.cxx"
	"src/command/Settings.h" "src/command/Settings.cxx"
	"src/command/Units.h" "src/command/Units.cxx"
	"src/command/Material.h" "src/command/Material.cxx"
	"src/command/Pattern.h" "src/command/Pattern.cxx"
	"src/command/Look.h" "src/command/Look.cxx"
	"src/command/TextureSet.h" "src/command/TextureSet.cxx"
	"src/command/Placement.h" "src/command/Placement.cxx"
	"src/command/Transform.h" "src/command/Transform.cxx"
	"src/command/Vertex.h" "src/command/Vertex.cxx"
	"src/command/Topology.h" "src/command/Topology.cxx"
	"src/command/Unique.h" "src/command/Unique.cxx"
	"src/command/Uvs.h" "src/command/Uvs.cxx"
	"src/command/blend/Change.h" "src/command/blend/Change.cxx"
	"src/command/skin/Automatic.h" "src/command/skin/Automatic.cxx"
	"src/command/skin/Bones.h" "src/command/skin/Bones.cxx"
	"src/command/skin/Change.h" "src/command/skin/Change.cxx"
	"src/command/skin/Held.h" "src/command/skin/Held.cxx"
	"src/command/skin/Shares.h" "src/command/skin/Shares.cxx"
	"src/command/skin/Weighed.h" "src/command/skin/Weighed.cxx"
	"src/command/skin/Weighing.h"
	"src/command/weight/Change.h" "src/command/weight/Change.cxx"
	"src/command/weight/Groups.h" "src/command/weight/Groups.cxx"
	"src/command/weight/Mirroring.h"
	"src/command/weight/Paint.h" "src/command/weight/Paint.cxx"
	"src/command/weight/Painting.h"
	"src/command/weight/Points.h" "src/command/weight/Points.cxx"
	"src/command/Reorder.h" "src/command/Reorder.cxx"
	"src/command/Rekeyed.h" "src/command/Rekeyed.cxx"
	"src/command/Rest.h" "src/command/Rest.cxx"
	"src/command/Place.h" "src/command/Place.cxx"

	"src/tool/Tool.h"
	"src/tool/Router.h" "src/tool/Router.cxx"
	"src/tool/CameraControl.h" "src/tool/CameraControl.cxx"
	"src/tool/CameraLock.h" "src/tool/CameraLock.cxx"
	"src/selection/ChosenCurveKey.h" "src/selection/ChosenCurveKey.cxx"
	"src/selection/ChosenMaterial.h" "src/selection/ChosenMaterial.cxx"
	"src/selection/ChosenKeys.h" "src/selection/ChosenKeys.cxx"
	"src/selection/ChosenSlots.h" "src/selection/ChosenSlots.cxx"
	"src/selection/SelectMask.h" "src/selection/SelectMask.cxx"
	"src/tool/Select.h" "src/tool/Select.cxx"
	"src/tool/Transform.h" "src/tool/Transform.cxx"
	"src/tool/Surface.h" "src/tool/Surface.cxx"
	"src/tool/WeightBrush.h" "src/tool/WeightBrush.cxx"
	"src/tool/Picker.h" "src/tool/Picker.cxx"

	"src/manipulator/Manipulator.h" "src/manipulator/Manipulator.cxx"
	"src/manipulator/Target.h" "src/manipulator/Target.cxx"
	"src/manipulator/FigurePart.h" "src/manipulator/FigurePart.cxx"
	"src/manipulator/FlatJoint.h" "src/manipulator/FlatJoint.cxx"
	"src/manipulator/LatticePart.h" "src/manipulator/LatticePart.cxx"
	"src/manipulator/Motion.h"
	"src/manipulator/Translate.h" "src/manipulator/Translate.cxx"
	"src/manipulator/Rotate.h" "src/manipulator/Rotate.cxx"
	"src/manipulator/Scale.h" "src/manipulator/Scale.cxx")

target_include_directories("v3dlib_editor" PUBLIC ${V3D_ROOT})
target_link_libraries("v3dlib_editor" PUBLIC
	v3dlib_animation
	v3dlib_asset
	v3dlib_brep
	v3dlib_colour
	v3dlib_curve
	v3dlib_engine
	v3dlib_event
	v3dlib_image
	v3dlib_interchange
	v3dlib_log
	v3dlib_material
	v3dlib_material_materialx
	v3dlib_material_textures
	v3dlib_model
	v3dlib_moya
	v3dlib_render
	v3dlib_rib
	v3dlib_script
	v3dlib_type
	v3dlib_shell
	v3dlib_ui
	v3dlib_window)

# PRIVATE: what only the editor's sources use. The renderer loads the ui's images, the project
# store writes through the database, and the document imports glTF and USD. The controller reads
# the mouse's held buttons and shows the version. moya is PUBLIC, since the moya delegate's header
# holds moya's scene, and so is the MaterialX library, whose definitions a header gives
target_link_libraries("v3dlib_editor" PRIVATE v3dlib_asset_media v3dlib_database v3dlib_input v3dlib_interchange_gltf
	v3dlib_interchange_usd v3dlib_version)

# the shaded pass's own stages, which a view draws its meshes' surfaces with
v3d_add_shader("v3dlib_editor" "shaders/shaded.vert")
v3d_add_shader("v3dlib_editor" "shaders/shaded.frag")

add_executable("vertical3d" "src/main.cxx")
target_link_libraries(vertical3d PRIVATE v3dlib_editor v3dlib_engine)

# a batch render runs moya.exe, which the editor finds beside itself
v3d_copy_program(vertical3d moya)

# the render view renders through moya's CPU device, which loads its libraries from beside the
# editor, and reads materials against MaterialX's standard libraries, which it finds there too
v3d_moya_cpu_libraries(vertical3d)
v3d_moya_materialx_libraries(vertical3d)

# built with a GPU back end, the render view renders on the GPU through the back end's library
# beside the editor, which the copy of moya beside it loads too. A build with both copies both
if(V3D_MOYA_CUDA)
	v3d_moya_cuda_libraries(vertical3d)
endif()
if(V3D_MOYA_HIP)
	v3d_moya_hip_libraries(vertical3d)
endif()

# importing a USD stage reads OpenUSD's plugins from beside the editor
v3d_copy_usd_plugins(vertical3d)
v3d_install_usd_plugins()

v3d_add_shared_data(vertical3d)
v3d_add_app_data(vertical3d)
v3d_add_app_icon(vertical3d "data/icon.svg")
v3d_install_app(vertical3d "Vertical3D Editor")

# a windows subsystem executable, so no console opens beside the app's window. It starts in
# the WinMain that SDL_main.h supplies, and WinMain calls main.
set_target_properties(vertical3d PROPERTIES WIN32_EXECUTABLE TRUE)

# The headless run: the editor as a console program, which runs a script against a project with
# no window. A shell waits for it and reads its exit status. It shares the editor's user, so it
# keeps the same log and settings
add_executable("vertical3d-headless" "src/headless.cxx")
target_link_libraries(vertical3d-headless PRIVATE v3dlib_editor v3dlib_engine)

# it is built beside the editor, and runs the moya.exe the editor's build puts there, with the
# libraries moya loads and OpenUSD's plugins
add_dependencies(vertical3d-headless vertical3d)

# it reads the editor's config from its own data directory
v3d_add_app_data(vertical3d-headless)
v3d_install_app(vertical3d-headless "Vertical3D Headless")

if(V3D_BUILD_TESTS)
	add_subdirectory("tests")
endif()
