"""Generate pillars.glb, the file the editor's scene example imports, with Blender's own glTF
exporter, written to the editor's data/scripts/examples directory.

The file holds one mesh that two nodes show, so an import of it gives two items that share one
geometry.

  Pillar       an eight-sided column half a unit across and two units tall, its base
               at its origin
  LeftPillar   the pillar at (-1.5, 0, 0)
  RightPillar  the pillar at (1.5, 0, 0), showing the same mesh

Blender is z up and glTF y up; the exporter converts, so the pillars stand along +y in the file.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python vertical3d/assets/make_example_pillars.py
"""

import pathlib

import bpy

OUT = pathlib.Path(__file__).resolve().parent.parent / "data" / "scripts" / "examples" / "pillars.glb"


def clear():
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh)
    for camera in list(bpy.data.cameras):
        bpy.data.cameras.remove(camera)
    for light in list(bpy.data.lights):
        bpy.data.lights.remove(light)


def build():
    bpy.ops.mesh.primitive_cylinder_add(vertices=8, radius=0.25, depth=2.0, location=(0.0, 0.0, 1.0))
    left = bpy.context.active_object
    # the column's base is its origin, so the item stands where it is placed
    bpy.ops.object.transform_apply(location=True, rotation=False, scale=False)
    left.name = "LeftPillar"
    left.data.name = "Pillar"
    left.location = (-1.5, 0.0, 0.0)

    right = bpy.data.objects.new("RightPillar", left.data)
    bpy.context.scene.collection.objects.link(right)
    right.location = (1.5, 0.0, 0.0)


def export():
    bpy.ops.export_scene.gltf(
        filepath=str(OUT),
        export_format="GLB",
        export_yup=True,
        export_cameras=False,
        export_lights=False,
        export_animations=False,
        export_materials="NONE",
        export_apply=False,
    )


clear()
build()
export()
print("wrote", OUT)
