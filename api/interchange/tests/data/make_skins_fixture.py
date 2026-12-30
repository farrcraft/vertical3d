"""Generate skins.glb, skins.usda and skins.json: a mesh that follows bones, built by Blender and
written by its own exporters, so the readers are asserted against what a real exporter writes. The
scene runs from frame 1 to frame 5, at 24 frames a second.

  Rig   an armature two units along x and turned 30 degrees about z, of a chain of five bones along
        its z axis, Bone0 to Bone4, each a unit long. Bone1 turns about its x axis from 0 degrees at
        frame 1 to 90 at frame 5, and Bone3 by 40 degrees, both in straight lines.
  Arm   a column of six rings of four points, its mesh ArmMesh, bound to the bones. A ring half way
        along a bone follows it alone, and one between two bones each of them by half. One point
        of the top ring follows all five bones, by 0.1, 0.15, 0.2, 0.25 and 0.3. One point of the
        lowest ring is in no group, so Blender's glTF exporter gives it a joint of its own.

skins.json has where each of Arm's points is at frames 1, 3 and 5, as Blender deforms it, in y up
axes, which the readers give both files in.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/interchange/tests/data/make_skins_fixture.py
"""

import json
import math
import pathlib

import bpy

HERE = pathlib.Path(__file__).resolve().parent
GLB = HERE / "skins.glb"
USDA = HERE / "skins.usda"
JSON = HERE / "skins.json"
BONES = 5
FIRST = 1
LAST = 5
FRAMES = [1, 3, 5]


def clear():
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing, do_unlink=True)


def armature():
    data = bpy.data.armatures.new("RigBones")
    rig = bpy.data.objects.new("Rig", data)
    bpy.context.scene.collection.objects.link(rig)
    rig.location = (2.0, 0.0, 0.0)
    rig.rotation_euler = (0.0, 0.0, math.radians(30.0))
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    above = None
    for index in range(BONES):
        bone = data.edit_bones.new("Bone" + str(index))
        bone.head = (0.0, 0.0, float(index))
        bone.tail = (0.0, 0.0, float(index + 1))
        bone.parent = above
        above = bone
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def column():
    """Six rings of a square of half a unit, at heights of 0.5, 1, 1.5, 2.5, 3.5 and 4.5."""
    heights = [0.5, 1.0, 1.5, 2.5, 3.5, 4.5]
    corners = [(-0.25, -0.25), (0.25, -0.25), (0.25, 0.25), (-0.25, 0.25)]
    points = [(x, y, z) for z in heights for x, y in corners]
    faces = []
    for ring in range(len(heights) - 1):
        for side in range(4):
            here = ring * 4
            faces.append((here + side, here + (side + 1) % 4, here + 4 + (side + 1) % 4, here + 4 + side))
    mesh = bpy.data.meshes.new("ArmMesh")
    mesh.from_pydata(points, [], faces)
    mesh.shade_smooth()
    arm = bpy.data.objects.new("Arm", mesh)
    bpy.context.scene.collection.objects.link(arm)
    groups = [arm.vertex_groups.new(name="Bone" + str(index)) for index in range(BONES)]
    for vertex, (_, _, height) in enumerate(points):
        if vertex == 0:
            continue
        if vertex == len(points) - 1:
            for group, weight in zip(groups, (0.1, 0.15, 0.2, 0.25, 0.3)):
                group.add([vertex], weight, "REPLACE")
        elif height == int(height):
            groups[int(height) - 1].add([vertex], 0.5, "REPLACE")
            groups[int(height)].add([vertex], 0.5, "REPLACE")
        else:
            groups[int(height)].add([vertex], 1.0, "REPLACE")
    return arm


def pose(rig):
    for name, degrees in (("Bone1", 90.0), ("Bone3", 40.0)):
        bone = rig.pose.bones[name]
        bone.rotation_mode = "XYZ"
        for frame, angle in ((FIRST, 0.0), (LAST, degrees)):
            bone.rotation_euler = (math.radians(angle), 0.0, 0.0)
            bone.keyframe_insert("rotation_euler", frame=frame)
    for layer in rig.animation_data.action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    for point in curve.keyframe_points:
                        point.interpolation = "LINEAR"


def points_of(arm):
    seen = arm.evaluated_get(bpy.context.evaluated_depsgraph_get())
    places = [seen.matrix_world @ vertex.co for vertex in seen.data.vertices]
    # the sum gives a zero with no sign
    return [[round(each, 5) + 0.0 for each in (place.x, place.z, -place.y)] for place in places]


clear()
rig = armature()
arm = column()
arm.parent = rig
arm.modifiers.new("Rig", "ARMATURE").object = rig
pose(rig)
scene = bpy.context.scene
scene.render.fps = 24
scene.frame_start = FIRST
scene.frame_end = LAST
shown = {}
for frame in FRAMES:
    scene.frame_set(frame)
    shown[str(frame)] = points_of(arm)
scene.frame_set(FIRST)
bpy.ops.object.select_all(action="SELECT")
bpy.ops.export_scene.gltf(
    filepath=str(GLB),
    export_format="GLB",
    use_selection=True,
    export_yup=True,
    export_materials="NONE",
    export_animations=True,
    export_all_influences=True,
)
bpy.ops.wm.usd_export(
    filepath=str(USDA),
    selected_objects_only=True,
    export_animation=True,
    export_armatures=True,
    export_materials=False,
    convert_world_material=False,
    author_blender_name=False,
)
JSON.write_text(json.dumps(shown, indent=1) + "\n", encoding="utf-8", newline="\n")
print("wrote", GLB, USDA, "and", JSON)
