"""Generate blender_character.glb, blender_character.usda and blender_character.json: a character
modelled, rigged and keyed in Blender and written by its own exporters, so the editor is held to a
character another tool made. The scene runs from frame 0 to frame 24, at 24 frames a second.

  Rig   an armature of 14 bones: Hips, Spine, Chest and Head up the middle, and on each side
        UpperArm, LowerArm, Thigh, Shin and Foot, the left ones ending in .L and the right in .R.
        The bones bend from frame 0 to 18 and part of the way back by frame 24, in straight lines.
  Body  one mesh, 1.8 units tall, made by the skin modifier round a frame of points. It faces -y in
        Blender, and has the four greatest of the weights Blender's automatic weights give each point.

blender_character.json has where each of Body's points is at frames 0, 18 and 24, as Blender deforms
it, in y up axes, which the readers give both files in.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python vertical3d/tests/fixtures/make_blender_character.py
"""

import json
import math
import pathlib

import bpy

HERE = pathlib.Path(__file__).resolve().parent
FRAMES = [0, 18, 24]
LAST = 24

# a point of the frame the body is made round: where it is, how thick the body is there across and
# from front to back, and the point it is joined to
FRAME = {
    "hips": ((0.0, 0.0, 0.95), (0.15, 0.11), None),
    "waist": ((0.0, 0.0, 1.12), (0.12, 0.09), "hips"),
    "chest": ((0.0, 0.0, 1.32), (0.16, 0.11), "waist"),
    "neck": ((0.0, 0.0, 1.5), (0.055, 0.055), "chest"),
    "head": ((0.0, -0.02, 1.62), (0.1, 0.11), "neck"),
    "crown": ((0.0, -0.01, 1.74), (0.07, 0.08), "head"),
}
for side, sign in (("L", 1.0), ("R", -1.0)):
    FRAME |= {
        "shoulder." + side: ((0.2 * sign, 0.0, 1.41), (0.06, 0.06), "chest"),
        "elbow." + side: ((0.46 * sign, 0.0, 1.38), (0.045, 0.045), "shoulder." + side),
        "wrist." + side: ((0.7 * sign, -0.02, 1.36), (0.035, 0.035), "elbow." + side),
        "hand." + side: ((0.82 * sign, -0.03, 1.35), (0.05, 0.03), "wrist." + side),
        "thigh." + side: ((0.1 * sign, 0.0, 0.82), (0.085, 0.085), "hips"),
        "knee." + side: ((0.12 * sign, -0.01, 0.5), (0.06, 0.06), "thigh." + side),
        "ankle." + side: ((0.12 * sign, 0.02, 0.12), (0.045, 0.045), "knee." + side),
        "toe." + side: ((0.13 * sign, -0.14, 0.05), (0.05, 0.035), "ankle." + side),
    }

# a bone: its head, its tail, and the bone above it
BONES = {
    "Hips": ((0.0, 0.0, 0.95), (0.0, 0.0, 1.1), None),
    "Spine": ((0.0, 0.0, 1.1), (0.0, 0.0, 1.28), "Hips"),
    "Chest": ((0.0, 0.0, 1.28), (0.0, 0.0, 1.5), "Spine"),
    "Head": ((0.0, 0.0, 1.5), (0.0, 0.0, 1.8), "Chest"),
}
for side, sign in (("L", 1.0), ("R", -1.0)):
    BONES |= {
        "UpperArm." + side: ((0.17 * sign, 0.0, 1.41), (0.46 * sign, 0.0, 1.38), "Chest"),
        "LowerArm." + side: ((0.46 * sign, 0.0, 1.38), (0.82 * sign, -0.03, 1.35), "UpperArm." + side),
        "Thigh." + side: ((0.1 * sign, 0.0, 0.88), (0.12 * sign, -0.01, 0.5), "Hips"),
        "Shin." + side: ((0.12 * sign, -0.01, 0.5), (0.12 * sign, 0.02, 0.12), "Thigh." + side),
        "Foot." + side: ((0.12 * sign, 0.02, 0.12), (0.13 * sign, -0.16, 0.04), "Shin." + side),
    }

# the turn of a bone about its own axes in degrees, on frame 18
TURNS = {
    "Spine": (12.0, 0.0, 0.0),
    "Chest": (0.0, 20.0, 0.0),
    "Head": (0.0, -25.0, 0.0),
    "UpperArm.L": (0.0, 0.0, 60.0),
    "LowerArm.L": (0.0, 0.0, 70.0),
    "UpperArm.R": (0.0, 0.0, 50.0),
    "LowerArm.R": (35.0, 0.0, 0.0),
    "Thigh.L": (-55.0, 0.0, 0.0),
    "Shin.L": (70.0, 0.0, 0.0),
    "Foot.L": (-15.0, 0.0, 0.0),
    "Thigh.R": (12.0, 0.0, 0.0),
}


def body():
    names = list(FRAME)
    mesh = bpy.data.meshes.new("BodyMesh")
    mesh.from_pydata(
        [place for place, _, _ in FRAME.values()],
        [(names.index(above), names.index(name)) for name, (_, _, above) in FRAME.items() if above],
        [],
    )
    made = bpy.data.objects.new("Body", mesh)
    bpy.context.scene.collection.objects.link(made)
    bpy.context.view_layer.objects.active = made
    made.select_set(True)
    skin = made.modifiers.new("Skin", "SKIN")
    skin.use_smooth_shade = True
    for name, spot in zip(names, mesh.skin_vertices[0].data):
        spot.radius = FRAME[name][1]
        spot.use_root = name == "hips"
    made.modifiers.new("Round", "SUBSURF").levels = 1
    for modifier in ("Skin", "Round"):
        bpy.ops.object.modifier_apply(modifier=modifier)
    clay = bpy.data.materials.new("Clay")
    clay.use_nodes = True
    surface = next(node for node in clay.node_tree.nodes if node.type == "BSDF_PRINCIPLED")
    surface.inputs["Base Color"].default_value = (0.55, 0.22, 0.12, 1.0)
    surface.inputs["Roughness"].default_value = 0.6
    made.data.materials.append(clay)
    return made


def armature():
    data = bpy.data.armatures.new("RigBones")
    rig = bpy.data.objects.new("Rig", data)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (head, tail, above) in BONES.items():
        bone = data.edit_bones.new(name)
        bone.head = head
        bone.tail = tail
        bone.parent = data.edit_bones[above] if above else None
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def pose(rig):
    for bone in rig.pose.bones:
        bone.rotation_mode = "XYZ"
        turn = TURNS.get(bone.name, (0.0, 0.0, 0.0))
        for frame, share in ((0, 0.0), (18, 1.0), (LAST, 0.6)):
            bone.rotation_euler = [math.radians(each * share) for each in turn]
            bone.keyframe_insert("rotation_euler", frame=frame)
    for layer in rig.animation_data.action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    for point in curve.keyframe_points:
                        point.interpolation = "LINEAR"


def points_of(shown):
    seen = shown.evaluated_get(bpy.context.evaluated_depsgraph_get())
    places = [seen.matrix_world @ vertex.co for vertex in seen.data.vertices]
    # the sum gives a zero with no sign
    return [[round(each, 5) + 0.0 for each in (place.x, place.z, -place.y)] for place in places]


bpy.ops.wm.read_factory_settings(use_empty=True)
made = body()
rig = armature()
bpy.ops.object.select_all(action="DESELECT")
made.select_set(True)
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.parent_set(type="ARMATURE_AUTO")
bpy.context.view_layer.objects.active = made
bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=4)
bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
pose(rig)
scene = bpy.context.scene
scene.render.fps = 24
scene.frame_start = 0
scene.frame_end = LAST
shown = {}
for frame in FRAMES:
    scene.frame_set(frame)
    shown[str(frame)] = points_of(made)
scene.frame_set(0)
bpy.ops.export_scene.gltf(
    filepath=str(HERE / "blender_character.glb"),
    export_format="GLB",
    export_animations=True,
    export_all_influences=True,
)
bpy.ops.wm.usd_export(
    filepath=str(HERE / "blender_character.usda"),
    export_animation=True,
    export_armatures=True,
    convert_world_material=False,
    author_blender_name=False,
)
(HERE / "blender_character.json").write_text(json.dumps(shown) + "\n", encoding="utf-8", newline="\n")
loose = sum(1 for vertex in made.data.vertices if not vertex.groups)
print("wrote a character of", len(made.data.vertices), "points,", loose, "of them in no group")
