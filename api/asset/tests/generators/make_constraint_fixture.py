"""Generate constrained.glb and constrained_poses.json in data/skins: a skeleton whose constraints
are set up in Blender, exported by its own glTF exporter, with the constraints written in the
engine's V3D_rig extension, and the poses Blender solves them to.

  thigh, shin   a leg of two bones, bent by an IK constraint to reach heel, towards the pole knee
  sword         a Copy Transforms constraint to hand, whose influence is keyed from 0 to 1
  tail.0 to .2  a chain laid by a Spline IK constraint along a Bezier curve that moves with rail,
                each bone keeping its length, and tail.end the bone at its end
  jaw           a Limit Rotation constraint, which V3D_rig has no kind for
  ear           a spring, which Blender has no constraint for and this script sets up
  root          turns through the clip and carries the rest

The clip is play, over one second at 24 frames a second. The script mutes each constraint it can
write before it exports, so that the file's keys are what the constraints start from. Blender's
exporter samples every constraint that is left into its bone's keys, and the script prints which
those are. It reads the rest from Blender: the bones, the targets, the curve, the bones' lengths and
the keys of an influence.

constrained_poses.json holds each joint's matrix as Blender poses it, with every constraint on, at
several times, in glTF's space. The joints it leaves out are in LEFT_OUT.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/asset/tests/generators/make_constraint_fixture.py
"""

import json
import math
import pathlib
import struct

import bpy
from mathutils import Matrix, Vector

OUT = pathlib.Path(__file__).resolve().parent.parent / "data" / "skins"
FPS = 24
EXTENSION = "V3D_rig"
FLOAT = 5126

# Blender's space to glTF's
TO_GLTF = Matrix(((1.0, 0.0, 0.0, 0.0), (0.0, 0.0, 1.0, 0.0), (0.0, -1.0, 0.0, 0.0), (0.0, 0.0, 0.0, 1.0)))

# name, parent, head and tail
BONES = [
    ("root", None, (0.0, 0.0, 0.0), (0.0, 0.0, 0.5)),
    ("thigh", "root", (0.2, 0.0, 2.0), (0.2, -0.15, 1.05)),
    ("shin", "thigh", (0.2, -0.15, 1.05), (0.2, 0.0, 0.1)),
    ("heel", "root", (0.2, 0.0, 0.3), (0.2, 0.3, 0.3)),
    ("knee", "root", (0.2, -2.0, 1.1), (0.2, -2.0, 1.4)),
    # well under half a turn from the sword, since at half a turn neither way round is the shorter
    ("hand", "root", (-0.6, 0.0, 1.5), (-0.8, 0.2, 1.6)),
    ("sword", "root", (-1.2, 0.2, 0.2), (-1.2, 0.2, 1.0)),
    ("rail", "root", (0.0, 0.5, 1.0), (0.0, 0.8, 1.0)),
    ("tail.0", "root", (0.0, 0.5, 1.0), (0.0, 0.9, 1.0)),
    ("tail.1", "tail.0", (0.0, 0.9, 1.0), (0.0, 1.3, 1.0)),
    ("tail.2", "tail.1", (0.0, 1.3, 1.0), (0.0, 1.7, 1.0)),
    ("tail.end", "tail.2", (0.0, 1.7, 1.0), (0.0, 1.8, 1.0)),
    ("jaw", "root", (0.0, -0.1, 2.2), (0.0, -0.4, 2.2)),
    ("ear", "root", (0.1, 0.0, 2.4), (0.1, 0.0, 2.8)),
]

# the curve's points, each with the handle before it and the one after
CURVE = [
    ((0.0, 0.2, 1.0), (0.0, 0.5, 1.0), (0.0, 0.9, 1.0)),
    ((0.1, 1.0, 1.5), (0.2, 1.2, 1.8), (0.3, 1.4, 2.1)),
    ((0.5, 1.6, 2.2), (0.6, 2.0, 2.2), (0.7, 2.3, 2.2)),
]
RESOLUTION = 256

# bone, what is keyed, and the frame and value of each key, in the bone's own space
KEYS = [
    ("root", "turn", [(0, ("Y", 0.0)), (24, ("Y", 30.0))]),
    ("heel", "location", [(0, (0.0, 0.0, 0.0)), (12, (0.1, -0.4, 0.5)), (24, (0.0, 0.3, 0.2))]),
    ("hand", "location", [(0, (0.0, 0.0, 0.0)), (24, (0.2, 0.3, 0.4))]),
    ("hand", "turn", [(0, ("X", 0.0)), (24, ("X", 80.0))]),
    ("rail", "turn", [(0, ("X", 0.0)), (24, ("X", -40.0))]),
    ("jaw", "turn", [(0, ("X", 0.0)), (24, ("X", 60.0))]),
]
INFLUENCE = [(0, 0.0), (12, 0.25), (24, 1.0)]
JAW_LIMIT = math.radians(25.0)

SPRING = {"name": "ear", "type": "physics", "strength": 60.0, "damping": 6.0, "gravity": 2.0}

# Blender has no spring, and leaves the bone at a chain's end to stand as its parent does, where a
# path turns it along the curve
LEFT_OUT = (SPRING["name"], "tail.end")

SAMPLED = range(0, FPS + 1, 4)


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.frame_start = 0
    scene.frame_end = FPS


def armature():
    data = bpy.data.armatures.new("Figure")
    rig = bpy.data.objects.new("Figure", data)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, parent, head, tail in BONES:
        bone = data.edit_bones.new(name)
        bone.head = head
        bone.tail = tail
        if parent is not None:
            bone.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def skin(rig):
    """A triangle on each bone, so that the file has a mesh and its skin every bone."""
    vertices, faces = [], []
    for _, _, head, tail in BONES:
        start = len(vertices)
        vertices += [Vector(head), Vector(tail), Vector(head) + Vector((0.05, 0.05, 0.05))]
        faces.append((start, start + 1, start + 2))
    mesh = bpy.data.meshes.new("Skin")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    body = bpy.data.objects.new("Skin", mesh)
    bpy.context.scene.collection.objects.link(body)
    body.parent = rig
    for index, (name, _, _, _) in enumerate(BONES):
        body.vertex_groups.new(name=name).add([index * 3, index * 3 + 1, index * 3 + 2], 1.0, "REPLACE")
    body.modifiers.new("Armature", "ARMATURE").object = rig
    return body


def curve(rig):
    data = bpy.data.curves.new("Bend", "CURVE")
    data.dimensions = "3D"
    data.resolution_u = RESOLUTION
    spline = data.splines.new("BEZIER")
    spline.bezier_points.add(len(CURVE) - 1)
    for point, (left, at, right) in zip(spline.bezier_points, CURVE):
        point.handle_left_type = point.handle_right_type = "FREE"
        point.handle_left, point.co, point.handle_right = left, at, right
    bend = bpy.data.objects.new("Bend", data)
    bpy.context.scene.collection.objects.link(bend)
    bend.parent = rig
    bend.parent_type = "BONE"
    bend.parent_bone = "rail"
    bpy.context.view_layer.update()
    bend.matrix_world = Matrix.Identity(4)
    return bend


def pole_angle(rig, first, last, pole):
    """The angle Blender's IK takes to bend a chain towards its pole, from the bones at rest."""
    bones = rig.data.bones
    start = bones[first].head_local
    along = bones[last].tail_local - start
    normal = along.cross(bones[pole].head_local - start)
    across = normal.cross(bones[first].tail_local - start)
    axis = bones[first].x_axis
    angle = axis.angle(across)
    return -angle if axis.cross(across).angle(bones[first].tail_local - start) < math.pi / 2.0 else angle


def constrain(rig, bend):
    bones = rig.pose.bones
    leg = bones["shin"].constraints.new("IK")
    leg.name = "leg"
    leg.target, leg.subtarget = rig, "heel"
    leg.pole_target, leg.pole_subtarget = rig, "knee"
    leg.pole_angle = pole_angle(rig, "thigh", "shin", "knee")
    leg.chain_count = 2

    held = bones["sword"].constraints.new("COPY_TRANSFORMS")
    held.name = "held"
    held.target, held.subtarget = rig, "hand"

    tail = bones["tail.2"].constraints.new("SPLINE_IK")
    tail.name = "tail"
    tail.target = bend
    tail.chain_count = 3
    tail.y_scale_mode = "BONE_ORIGINAL"
    tail.xz_scale_mode = "NONE"

    jaw = bones["jaw"].constraints.new("LIMIT_ROTATION")
    jaw.name = "jaw"
    jaw.owner_space = "LOCAL"
    jaw.use_limit_x = True
    jaw.max_x = JAW_LIMIT


def animate(rig):
    rig.animation_data_create()
    made = bpy.data.actions.new("play")
    rig.animation_data.action = made
    for name, what, frames in KEYS:
        bone = rig.pose.bones[name]
        bone.rotation_mode = "QUATERNION"
        for frame, value in frames:
            if what == "turn":
                bone.rotation_quaternion = Matrix.Rotation(math.radians(value[1]), 4, value[0]).to_quaternion()
                bone.keyframe_insert("rotation_quaternion", frame=frame)
            else:
                bone.location = value
                bone.keyframe_insert("location", frame=frame)
    held = rig.pose.bones["sword"].constraints["held"]
    for frame, influence in INFLUENCE:
        held.influence = influence
        held.keyframe_insert("influence", frame=frame)
    # the influence's keys are written as they are, and are linear in the file
    for bag in made.layers[0].strips[0].channelbags:
        for fcurve in bag.fcurves:
            for point in fcurve.keyframe_points:
                point.interpolation = "LINEAR"
    track = rig.animation_data.nla_tracks.new()
    track.name = "play"
    track.strips.new("play", 0, made)
    rig.animation_data.action = None


def written(rig, bone, constraint):
    """A Blender constraint as V3D_rig holds it, with joints by their bones' names, or None for one
    it cannot hold as Blender solves it."""
    fields = {"name": constraint.name, "weight": constraint.influence}
    if constraint.type == "IK" and constraint.chain_count == 2 and constraint.target == rig:
        fields |= {"type": "ik", "joints": [bone.parent.name, bone.name], "target": constraint.subtarget, "tip": [0.0, bone.bone.length, 0.0]}
        if constraint.pole_target == rig:
            fields["pole"] = constraint.pole_subtarget
        return fields
    if constraint.type == "COPY_TRANSFORMS" and constraint.target == rig and constraint.mix_mode == "REPLACE" and \
            constraint.owner_space == constraint.target_space == "WORLD":
        return fields | {"type": "transform", "joints": [bone.name], "target": constraint.subtarget}
    if constraint.type == "SPLINE_IK" and constraint.y_scale_mode == "BONE_ORIGINAL" and constraint.xz_scale_mode == "NONE":
        chain = [bone]
        while len(chain) < constraint.chain_count:
            chain.insert(0, chain[0].parent)
        # a joint's length in a path is the distance to the next one listed, so the chain needs the
        # bone at its end
        ends = [child for child in bone.children if (child.bone.head_local - bone.bone.tail_local).length < 1e-5]
        if not ends:
            return None
        chain.append(ends[0])
        bend = constraint.target
        into = rig.data.bones[bend.parent_bone].matrix_local.inverted()
        spline = bend.data.splines[0]
        points = [into @ at for point in spline.bezier_points for at in (point.handle_left, point.co, point.handle_right)]
        return fields | {"type": "path", "joints": [link.name for link in chain], "target": bend.parent_bone, "turn": "chain",
                         "vertices": points, "closed": spline.use_cyclic_u}
    return None


def poses(rig):
    """Every joint but those LEFT_OUT as Blender poses it, at each time."""
    names = [name for name, _, _, _ in BONES if name not in LEFT_OUT]
    found = {"joints": names, "times": [], "matrices": []}
    for frame in SAMPLED:
        bpy.context.scene.frame_set(frame)
        posed = rig.evaluated_get(bpy.context.evaluated_depsgraph_get()).pose.bones
        found["times"].append(round(frame / FPS, 6))
        found["matrices"].append([[round(value, 6) for column in (TO_GLTF @ posed[name].matrix).transposed() for value in column] for name in names])
    bpy.context.scene.frame_set(0)
    return found


def export(path, objects):
    for item in bpy.context.scene.objects:
        item.select_set(item in objects)
    bpy.ops.export_scene.gltf(
        filepath=str(path),
        export_format="GLB",
        use_selection=True,
        export_yup=True,
        export_skins=True,
        export_animations=True,
        export_animation_mode="NLA_TRACKS",
        export_morph=False,
        export_materials="NONE",
        export_normals=False,
    )


class Glb:
    """A .glb file whose JSON can be changed and whose buffer can be added to."""

    def __init__(self, path):
        data = path.read_bytes()
        length = struct.unpack_from("<I", data, 12)[0]
        self.json = json.loads(data[20:20 + length])
        start = 20 + length
        size = struct.unpack_from("<I", data, start)[0]
        self.binary = bytearray(data[start + 8:start + 8 + size])

    def write(self, values, kind, bounds=False):
        """A new accessor of the values, each a tuple of floats, and its index."""
        while len(self.binary) % 4:
            self.binary.append(0)
        offset = len(self.binary)
        for value in values:
            self.binary += struct.pack("<{}f".format(len(value)), *value)
        self.json["bufferViews"].append({"buffer": 0, "byteOffset": offset, "byteLength": len(self.binary) - offset})
        accessor = {"bufferView": len(self.json["bufferViews"]) - 1, "componentType": FLOAT, "count": len(values), "type": kind}
        if bounds:
            accessor["min"] = [min(value[i] for value in values) for i in range(len(values[0]))]
            accessor["max"] = [max(value[i] for value in values) for i in range(len(values[0]))]
        self.json["accessors"].append(accessor)
        return len(self.json["accessors"]) - 1

    def save(self, path):
        while len(self.binary) % 4:
            self.binary.append(0)
        self.json["buffers"][0]["byteLength"] = len(self.binary)
        text = json.dumps(self.json, separators=(",", ":")).encode("utf-8")
        while len(text) % 4:
            text += b" "
        out = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(text) + 8 + len(self.binary))
        out += struct.pack("<II", len(text), 0x4E4F534A) + text
        out += struct.pack("<II", len(self.binary), 0x004E4942) + bytes(self.binary)
        path.write_bytes(out)


def finish(path, constraints, lengths):
    glb = Glb(path)
    named = {node["name"]: index for index, node in enumerate(glb.json["nodes"])}
    held = []
    for fields in constraints:
        fields = dict(fields)
        fields["joints"] = [named[joint] for joint in fields["joints"]]
        for key in ("target", "pole"):
            if key in fields:
                fields[key] = named[fields[key]]
        if "vertices" in fields:
            fields["vertices"] = glb.write([tuple(point) for point in fields["vertices"]], "VEC3")
        held.append(fields)
    ear = SPRING["name"]
    held.append(SPRING | {"joint": named[ear], "tip": [0.0, lengths[ear], 0.0]})
    glb.json.setdefault("extensions", {})[EXTENSION] = {"constraints": held}

    clip = glb.json["animations"][0]
    keyed = [fields["name"] for fields in held].index("held")
    clip["samplers"].append({
        "input": glb.write([(frame / FPS,) for frame, _ in INFLUENCE], "SCALAR", bounds=True),
        "output": glb.write([(influence,) for _, influence in INFLUENCE], "SCALAR"),
        "interpolation": "LINEAR",
    })
    clip["channels"].append({
        "sampler": len(clip["samplers"]) - 1,
        "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {
            "pointer": "/extensions/{}/constraints/{}/weight".format(EXTENSION, keyed)}}},
    })
    # the spring starts at rest again halfway through
    clip["extensions"] = {EXTENSION: {"resets": [{"time": 0.5, "constraint": len(held) - 1}]}}
    glb.json["extensionsUsed"] = sorted(set(glb.json.get("extensionsUsed", [])) | {EXTENSION, "KHR_animation_pointer"})
    glb.save(path)
    print("wrote " + str(path))


def main():
    clear()
    rig = armature()
    body = skin(rig)
    bend = curve(rig)
    constrain(rig, bend)
    animate(rig)

    solved = poses(rig)
    constraints = []
    for bone in rig.pose.bones:
        for constraint in bone.constraints:
            fields = written(rig, bone, constraint)
            if fields is None:
                print("baked into its bone's keys: {} on {}".format(constraint.type, bone.name))
                continue
            constraints.append(fields)
            constraint.mute = True

    path = OUT / "constrained.glb"
    export(path, (rig, body))
    finish(path, constraints, {bone.name: bone.length for bone in rig.data.bones})
    (OUT / "constrained_poses.json").write_text(json.dumps(solved, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")


main()
