"""Generate skinned.blend and skinned.usda beside this script: a column an armature bends, made in
Blender, and the same scene written by Blender's own USD exporter, so that moya's add-on for Blender
is held to the delegate in a host of its own.

  Column  a column of square section, three units high and smooth, of a red Principled BSDF. Two
          bones bend it
  Light   a sphere light of a quarter unit's radius above and beside the column
  Camera  looking level at the column from in front of it

The scene's Hydra export is by USD, which writes the armature as a skeleton in the pose it stands
in, and leaves the bending to the delegate's OpenUSD. The scene has no world, so the light alone
lights it. The exported stage is given a render settings prim, with the camera, the scene's
resolution and the add-on's default of 64 samples.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python moya/hydra/tests/data/make_skinned_scene.py
"""

import math
import pathlib

import bpy
from pxr import Gf, Sdf, Usd, UsdGeom, UsdRender

DATA = pathlib.Path(__file__).resolve().parent
BLEND = DATA / "skinned.blend"
STAGE = DATA / "skinned.usda"
WIDTH = 32
HEIGHT = 24
SAMPLES = 64
RINGS = 13
TALL = 3.0

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.world = None
scene.render.resolution_x = WIDTH
scene.render.resolution_y = HEIGHT
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "OPEN_EXR"
scene.render.image_settings.color_depth = "32"
scene.hydra.export_method = "USD"

red = bpy.data.materials.new("Red")
red.use_nodes = True
shader = red.node_tree.nodes["Principled BSDF"]
shader.inputs["Base Color"].default_value = (0.8, 0.1, 0.1, 1.0)
shader.inputs["Roughness"].default_value = 0.5

points = []
for ring in range(RINGS):
    height = TALL * ring / (RINGS - 1)
    points += [(-0.4, -0.4, height), (0.4, -0.4, height), (0.4, 0.4, height), (-0.4, 0.4, height)]
faces = [(3, 2, 1, 0), tuple(4 * (RINGS - 1) + corner for corner in range(4))]
for ring in range(RINGS - 1):
    for corner in range(4):
        beside = (corner + 1) % 4
        faces.append((4 * ring + corner, 4 * ring + beside, 4 * ring + 4 + beside, 4 * ring + 4 + corner))
mesh = bpy.data.meshes.new("Column")
mesh.from_pydata(points, [], faces)
mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
mesh.materials.append(red)
column = bpy.data.objects.new("Column", mesh)
scene.collection.objects.link(column)

bones = bpy.data.objects.new("Bones", bpy.data.armatures.new("Bones"))
scene.collection.objects.link(bones)
bpy.context.view_layer.objects.active = bones
bpy.ops.object.mode_set(mode="EDIT")
lower = bones.data.edit_bones.new("Lower")
lower.head, lower.tail = (0.0, 0.0, 0.0), (0.0, 0.0, TALL / 2)
upper = bones.data.edit_bones.new("Upper")
upper.head, upper.tail = (0.0, 0.0, TALL / 2), (0.0, 0.0, TALL)
upper.parent = lower
bpy.ops.object.mode_set(mode="POSE")

# the weight passes from one bone to the other over the middle third of the column
groups = {name: column.vertex_groups.new(name=name) for name in ("Lower", "Upper")}
for index, (_, _, height) in enumerate(points):
    share = min(max(3.0 * height / TALL - 1.0, 0.0), 1.0)
    groups["Lower"].add([index], 1.0 - share, "REPLACE")
    groups["Upper"].add([index], share, "REPLACE")
column.parent = bones
column.modifiers.new("Armature", "ARMATURE").object = bones

turned = bones.pose.bones["Upper"]
turned.rotation_mode = "XYZ"
turned.rotation_euler = (math.radians(20.0), 0.0, math.radians(60.0))
bpy.ops.object.mode_set(mode="OBJECT")

bpy.ops.object.light_add(type="POINT", location=(2.0, -3.0, 4.0))
light = bpy.context.active_object
light.name = "Light"
light.data.energy = 600.0
light.data.shadow_soft_size = 0.25

bpy.ops.object.camera_add(location=(0.0, -7.0, 1.5), rotation=(math.radians(90.0), 0.0, 0.0))
camera = bpy.context.active_object
camera.name = "Camera"
scene.camera = camera

bpy.ops.wm.save_as_mainfile(filepath=str(BLEND), compress=True)
bpy.ops.wm.usd_export(filepath=str(STAGE), export_materials=True)

stage = Usd.Stage.Open(str(STAGE))
cameras = [prim.GetPath() for prim in stage.Traverse() if prim.IsA(UsdGeom.Camera)]
settings = UsdRender.Settings.Define(stage, "/Render/Settings")
settings.CreateCameraRel().SetTargets(cameras)
settings.CreateResolutionAttr().Set(Gf.Vec2i(WIDTH, HEIGHT))
settings.GetPrim().CreateAttribute("moya:samples", Sdf.ValueTypeNames.Int).Set(SAMPLES)
stage.SetMetadata("renderSettingsPrimPath", "/Render/Settings")
stage.Save()

print(f"wrote {BLEND} and {STAGE}")
