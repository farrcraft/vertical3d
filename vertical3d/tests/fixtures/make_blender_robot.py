"""Generate blender_robot.glb and blender_robot.usda: the editor's robot example, imported into
Blender and exported again by Blender's own glTF and USD exporters, so the editor's readers are
asserted against what Blender keeps of the editor's exports.

  blender_robot.glb   demos/diorama/data/models/robot.glb, the editor's glTF export of
                      vertical3d/data/scripts/examples/robot.ts, imported and exported as glTF
                      with its animation, camera and light.
  blender_robot.usda  robot.usda beside this script, the editor's USD export of the same
                      example, imported and exported as USD with its animation. It names the
                      images in robot_textures, which the editor's export wrote beside it.

Both inputs are the editor's own exports, and the editor's suite fails when either differs from
what the example exports now. Run this again after copying a new export over either, and
robot_textures with robot.usda.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python vertical3d/tests/fixtures/make_blender_robot.py
"""

import pathlib

import bpy

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
GLB_IN = ROOT / "demos" / "diorama" / "data" / "models" / "robot.glb"
USDA_IN = HERE / "robot.usda"
GLB_OUT = HERE / "blender_robot.glb"
USDA_OUT = HERE / "blender_robot.usda"


def empty():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    # Blender gives a camera the vertical aperture its picture's shape gives, so the picture is
    # the shape of the robot's shot, four by three
    bpy.context.scene.render.resolution_x = 640
    bpy.context.scene.render.resolution_y = 480


def gltf():
    empty()
    bpy.ops.import_scene.gltf(filepath=str(GLB_IN))
    bpy.ops.export_scene.gltf(
        filepath=str(GLB_OUT),
        export_format="GLB",
        export_animations=True,
        export_cameras=True,
        export_lights=True,
    )


def usd():
    empty()
    bpy.ops.wm.usd_import(filepath=str(USDA_IN), import_textures_mode="IMPORT_NONE")
    scene = bpy.context.scene
    scene.frame_start = 1
    scene.frame_end = 49
    bpy.ops.wm.usd_export(
        filepath=str(USDA_OUT),
        export_animation=True,
        # the images stay the ones the editor wrote, named from beside the stage
        export_textures_mode="KEEP",
        relative_paths=True,
    )


gltf()
usd()
