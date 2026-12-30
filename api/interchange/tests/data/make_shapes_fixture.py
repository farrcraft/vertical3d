"""Generate shapes.glb and shapes.usda: meshes that deform, built by Blender and written by its own
glTF and USD exporters, so the readers are asserted against what real exporters write. The scene
runs from frame 1 to frame 5, at 24 frames a second.

  Face  a square of two units at the origin, its mesh FaceMesh, whose one face is smooth. It has two
        shape keys. Smile lifts the corner at (-1, -1) by 0.5 along z, and its weight is keyed from
        0 at frame 1 to 1 at frame 5, in a straight line. Frown lowers the corner at (1, 1) by 0.25,
        and its weight is 0.5.
  Flag  the same square four units along x, its mesh FlagMesh, in a lattice whose side at +y lifts
        by one unit along z from frame 1 to frame 5, in a straight line. The USD holds its points
        at each frame, and the glTF its square alone.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/interchange/tests/data/make_shapes_fixture.py
"""

import pathlib

import bpy

HERE = pathlib.Path(__file__).resolve().parent
GLB = HERE / "shapes.glb"
USDA = HERE / "shapes.usda"
FIRST = 1
LAST = 5


def clear():
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh)


def key_in_a_line(key):
    """Key a shape key's value from 0 at the first frame to 1 at the last."""
    for frame, value in ((FIRST, 0.0), (LAST, 1.0)):
        key.value = value
        key.keyframe_insert("value", frame=frame)
    for layer in key.id_data.animation_data.action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    for point in curve.keyframe_points:
                        point.interpolation = "LINEAR"


def square(name, x):
    bpy.ops.mesh.primitive_plane_add(size=2.0, location=(x, 0.0, 0.0))
    made = bpy.context.active_object
    made.name = name
    made.data.name = name + "Mesh"
    made.data.shade_smooth()
    return made


def corner_at(mesh, x, y):
    return next(vertex.index for vertex in mesh.vertices if vertex.co.x * x > 0.0 and vertex.co.y * y > 0.0)


def build():
    face = square("Face", 0.0)
    face.shape_key_add(name="Basis")
    smile = face.shape_key_add(name="Smile")
    smile.data[corner_at(face.data, -1.0, -1.0)].co.z = 0.5
    frown = face.shape_key_add(name="Frown", from_mix=False)
    frown.data[corner_at(face.data, 1.0, 1.0)].co.z = -0.25
    key_in_a_line(smile)
    frown.value = 0.5

    flag = square("Flag", 4.0)
    cage = bpy.data.objects.new("Cage", bpy.data.lattices.new("Cage"))
    cage.location = flag.location
    cage.scale = (2.0, 2.0, 2.0)
    bpy.context.scene.collection.objects.link(cage)
    for axis in ("u", "v", "w"):
        setattr(cage.data, "interpolation_type_" + axis, "KEY_LINEAR")
    cage.shape_key_add(name="Basis")
    lifted = cage.shape_key_add(name="Lifted")
    for point in lifted.data:
        if point.co.y > 0.0:
            point.co.z += 0.5   # one unit, by the lattice's scale
    key_in_a_line(lifted)
    flag.modifiers.new("Cage", "LATTICE").object = cage
    return [face, flag]


def export(objects):
    scene = bpy.context.scene
    scene.render.fps = 24
    scene.frame_start = FIRST
    scene.frame_end = LAST
    scene.frame_set(FIRST)
    bpy.ops.object.select_all(action="DESELECT")
    for each in objects:
        each.select_set(True)
    bpy.ops.export_scene.gltf(
        filepath=str(GLB),
        export_format="GLB",
        use_selection=True,
        export_yup=True,
        export_apply=False,
        export_materials="NONE",
        export_animations=True,
    )
    bpy.ops.wm.usd_export(
        filepath=str(USDA),
        selected_objects_only=True,
        export_animation=True,
        export_materials=False,
        convert_world_material=False,
        author_blender_name=False,
    )


clear()
export(build())
print("wrote", GLB, "and", USDA)
