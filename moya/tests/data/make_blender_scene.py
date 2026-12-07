"""Generate blender/scene.blend and blender/scene.usda: a scene made in Blender, and the same scene
written by Blender's own USD exporter, so that moya's add-on for Blender is held to moya.exe. The
stage lies apart from the reference scenes' stages, which are each held to a RIB file.

  Floor   a plane six units on a side, of a grey Principled BSDF
  Cube    a cube one unit on a side, resting on the floor, of a red Principled BSDF
  Light   a sphere light of a quarter unit's radius above and beside the cube
  Camera  looking down at the cube from in front of it

The scene has no world, so the light alone lights it. Blender writes its render as an EXR file of
32-bit floats. The exported stage is given a render settings prim, which Blender's exporter does
not write, with the camera, the scene's resolution and the samples Blender's render takes, the
add-on's default of 64, so that moya.exe renders the stage as Blender renders the scene.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python moya/tests/data/make_blender_scene.py
"""

import math
import pathlib

import bpy
from pxr import Gf, Sdf, Usd, UsdGeom, UsdRender

DATA = pathlib.Path(__file__).resolve().parent / "blender"
BLEND = DATA / "scene.blend"
STAGE = DATA / "scene.usda"
WIDTH = 64
HEIGHT = 48
SAMPLES = 64


def material(name, colour):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    shader = made.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*colour, 1.0)
    shader.inputs["Roughness"].default_value = 0.5
    return made


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.save_version = 0
scene = bpy.context.scene
scene.world = None
scene.render.resolution_x = WIDTH
scene.render.resolution_y = HEIGHT
scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = "OPEN_EXR"
scene.render.image_settings.color_depth = "32"

bpy.ops.mesh.primitive_plane_add(size=6.0, location=(0.0, 0.0, 0.0))
floor = bpy.context.active_object
floor.name = "Floor"
floor.data.materials.append(material("Grey", (0.5, 0.5, 0.5)))

bpy.ops.mesh.primitive_cube_add(size=1.0, location=(0.0, 0.0, 0.5))
cube = bpy.context.active_object
cube.name = "Cube"
cube.data.materials.append(material("Red", (0.8, 0.1, 0.1)))

bpy.ops.object.light_add(type="POINT", radius=0.25, location=(1.5, -1.0, 2.5))
light = bpy.context.active_object
light.name = "Light"
light.data.energy = 300.0

bpy.ops.object.camera_add(location=(4.0, -4.0, 3.0), rotation=(math.radians(65.0), 0.0, math.radians(45.0)))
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
