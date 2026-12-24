"""Generate the cut-out rig fixtures in data/rigs: two figures built in Blender, exported by its
own glTF exporter, and finished with what that exporter does not write.

  figure.glb   a body, a head, and two arms on two-bone chains. The near hand has an open and a
               closed attachment, and the near sleeve is a mesh weighted across the elbow. A
               second skin, armour, gives the body and head other images. The clip wave raises
               the near arm, closes the hand halfway, passes the far arm behind the body
               halfway, and reddens the body. Markers on the timeline key its events, a sound
               twice and a grab as the hand closes.
  effects.glb  one slot of each blend mode, a dark colour, a mesh with a deform target, a linked
               mesh in a second skin, a sequence, a clipping polygon, a bounding box, a point, a
               path, and a joint with a shear that inherits no rotation. The clip pulse turns a
               joint and keys the shear, the inheritance, a colour, a dark colour, the deform
               weight and the sequence.

Blender writes the armature, the textured planes, the skinned meshes, the shape key, the atlas
and the joints' keys. It writes no node visibility and nothing of the V3D_rig extension, and its
bones run along their own y. The script then turns each joint a quarter about z so that its x
runs along the bone, as V3D_rig has it, and writes the rest visibility, the extension, the
attachments Blender has no object for, and every key that is not a joint's or a deform weight's
through KHR_animation_pointer. It writes each marker on Blender's timeline as an event key, at the
marker's frame, and the marker's name is the event's. A marker holds nothing else, so the values a
key overrides are the script's.

Each figure stands in Blender's xz plane facing -y, so it stands in glTF's xy plane facing +z.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/asset/tests/generators/make_rig_fixtures.py
"""

import json
import math
import pathlib
import struct

import bpy
from mathutils import Matrix, Quaternion, Vector

OUT = pathlib.Path(__file__).resolve().parent.parent / "data" / "rigs"
FPS = 24
ATLAS = 64
EXTENSION = "V3D_rig"

FLOAT = 5126
BYTE = 5120
UNSIGNED_BYTE = 5121
COMPONENTS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
FORMATS = {FLOAT: "f", BYTE: "b", UNSIGNED_BYTE: "B"}

# turns a node's y onto its x: a joint's frame is its bone's node frame times this
QUARTER = Quaternion((0.0, 0.0, 1.0), math.pi / 2.0)
INHERIT = {"normal": 0, "onlyTranslation": 1, "noRotationOrReflection": 2, "noScale": 3, "noScaleOrReflection": 4}
SEQUENCE = {"hold": 0, "once": 1, "loop": 2, "pingpong": 3, "onceReverse": 4, "loopReverse": 5, "pingpongReverse": 6}

FIGURE = {
    "file": "figure.glb",
    "name": "figure",
    # name, parent, head and tail in the figure's plane
    "joints": [
        ("root", None, (0.0, 0.0), (0.0, 0.8)),
        ("body", "root", (0.0, 0.8), (0.0, 1.5)),
        ("head", "body", (0.0, 1.5), (0.0, 1.9)),
        ("farUpper", "body", (-0.25, 1.45), (-0.25, 1.1)),
        ("farLower", "farUpper", (-0.25, 1.1), (-0.25, 0.75)),
        ("nearUpper", "body", (0.25, 1.45), (0.25, 1.1)),
        ("nearLower", "nearUpper", (0.25, 1.1), (0.25, 0.75)),
    ],
    # name and colour of each rectangle of the atlas, in pixels from its top left
    "atlas": {
        "body": ((0, 0, 16, 24), (0.2, 0.4, 0.9)),
        "head": ((16, 0, 16, 16), (0.9, 0.8, 0.6)),
        "arm": ((32, 0, 8, 24), (0.3, 0.7, 0.3)),
        "open": ((40, 0, 8, 8), (0.9, 0.9, 0.2)),
        "closed": ((48, 0, 8, 8), (0.9, 0.5, 0.1)),
        "sleeve": ((56, 0, 8, 32), (0.6, 0.2, 0.6)),
        "armourBody": ((0, 32, 16, 24), (0.5, 0.5, 0.5)),
        "armourHead": ((16, 32, 16, 16), (0.7, 0.7, 0.7)),
    },
    # in the setup draw order, the back first
    "slots": [
        {"name": "body", "joint": "body", "attachment": "body"},
        {"name": "head", "joint": "head", "attachment": "head"},
        {"name": "farUpper", "joint": "farUpper", "attachment": "farUpper"},
        {"name": "farLower", "joint": "farLower", "attachment": "farLower"},
        {"name": "sleeve", "joint": "nearUpper", "attachment": "sleeve"},
        {"name": "hand", "joint": "nearLower", "attachment": "open"},
    ],
    # object, slot, the name the slot knows it by, centre, size and atlas rectangle
    "regions": [
        ("body.plain", "body", "body", (0.0, 1.15), (0.4, 0.75), "body"),
        ("head.plain", "head", "head", (0.0, 1.7), (0.35, 0.4), "head"),
        ("farUpper.plain", "farUpper", "farUpper", (-0.25, 1.275), (0.12, 0.4), "arm"),
        ("farLower.plain", "farLower", "farLower", (-0.25, 0.925), (0.1, 0.4), "arm"),
        ("open.plain", "hand", "open", (0.25, 0.68), (0.16, 0.16), "open"),
        ("closed.plain", "hand", "closed", (0.25, 0.68), (0.16, 0.16), "closed"),
        ("body.armour", "body", "body", (0.0, 1.15), (0.4, 0.75), "armourBody"),
        ("head.armour", "head", "head", (0.0, 1.7), (0.35, 0.4), "armourHead"),
    ],
    # object, slot, name, columns, rows with the joints that weight each, atlas rectangle
    "meshes": [
        ("sleeve.plain", "sleeve", "sleeve", (0.18, 0.32), [
            (1.45, [("nearUpper", 1.0)]),
            (1.275, [("nearUpper", 1.0)]),
            (1.1, [("nearUpper", 0.5), ("nearLower", 0.5)]),
            (0.925, [("nearLower", 1.0)]),
            (0.75, [("nearLower", 1.0)]),
        ], "sleeve", None),
    ],
    "skins": [
        ("plain", ["body.plain", "head.plain", "farUpper.plain", "farLower.plain", "sleeve.plain", "open.plain", "closed.plain"]),
        ("armour", ["body.armour", "head.armour"]),
    ],
    # what the timeline's markers key, by the names V3D_rig gives an event's fields
    "events": [
        {"name": "swish", "sound": "sounds/swish.wav", "volume": 0.5, "balance": -0.25},
        {"name": "grab", "integer": 1, "number": 0.25, "text": "soft"},
    ],
    "clips": {
        "wave": {
            # frame, event, and the values the key overrides
            "markers": [
                (6, "swish", {}),
                (12, "grab", {"integer": 3, "text": "firm"}),
                (18, "swish", {"volume": 0.75, "balance": 0.5}),
            ],
            # joint, and the frame and angle of each key
            "joints": [
                ("nearUpper", [(0, 0.0), (12, math.radians(50.0)), (24, math.radians(70.0))]),
                ("nearLower", [(0, 0.0), (24, math.radians(40.0))]),
            ],
            "visible": [("open.plain", [(0.0, 1), (0.5, 0)]), ("closed.plain", [(0.0, 0), (0.5, 1)])],
            "order": [("farUpper", [(0.0, 2), (0.5, -2)]), ("farLower", [(0.0, 3), (0.5, -1)])],
            "colour": [("body", [(0.0, (1.0, 1.0, 1.0, 1.0)), (1.0, (1.0, 0.6, 0.6, 1.0))])],
        },
    },
}

EFFECTS = {
    "file": "effects.glb",
    "name": "effects",
    "joints": [
        ("root", None, (0.0, 0.0), (0.0, 0.5)),
        ("a", "root", (0.0, 0.5), (0.0, 1.0)),
        ("b", "a", (0.0, 1.0), (0.0, 1.5)),
    ],
    "shear": {"b": (0.3, 0.0)},
    "inherit": {"b": "noRotationOrReflection"},
    "atlas": {
        "back": ((0, 0, 16, 16), (0.3, 0.3, 0.3)),
        "flag": ((16, 0, 16, 16), (0.8, 0.2, 0.2)),
        "flagAlt": ((32, 0, 16, 16), (0.2, 0.2, 0.8)),
        "shade": ((48, 0, 16, 16), (0.5, 0.8, 0.5)),
        "glow": ((0, 16, 16, 16), (1.0, 0.9, 0.4)),
        "light": ((16, 16, 16, 16), (0.4, 0.6, 1.0)),
        "spark0": ((32, 16, 8, 8), (1.0, 0.0, 0.0)),
        "spark1": ((40, 16, 8, 8), (0.0, 1.0, 0.0)),
        "spark2": ((48, 16, 8, 8), (0.0, 0.0, 1.0)),
    },
    "slots": [
        {"name": "back", "joint": "root", "attachment": "back"},
        {"name": "flag", "joint": "a", "attachment": "flag"},
        {"name": "mask", "joint": "a", "attachment": "mask"},
        {"name": "shade", "joint": "a", "attachment": "shade", "blend": "multiply"},
        {"name": "glow", "joint": "b", "attachment": "glow", "blend": "additive", "dark": (0.1, 0.0, 0.2)},
        {"name": "light", "joint": "b", "attachment": "light", "blend": "screen"},
        {"name": "spark", "joint": "b", "attachment": "spark"},
        {"name": "hit", "joint": "root", "attachment": "hit"},
        {"name": "muzzle", "joint": "b", "attachment": "muzzle"},
        {"name": "track", "joint": "root", "attachment": "track"},
    ],
    "regions": [
        ("back.plain", "back", "back", (0.0, 0.75), (1.2, 1.5), "back"),
        ("shade.plain", "shade", "shade", (0.15, 0.9), (0.4, 0.4), "shade"),
        ("glow.plain", "glow", "glow", (-0.15, 1.25), (0.4, 0.4), "glow"),
        ("light.plain", "light", "light", (0.15, 1.25), (0.4, 0.4), "light"),
        ("spark.plain", "spark", "spark", (0.0, 1.6), (0.2, 0.2), "spark0"),
    ],
    "meshes": [
        ("flag.plain", "flag", "flag", (-0.4, 0.4), [
            (0.6, [("a", 1.0)]),
            (1.0, [("a", 0.5), ("b", 0.5)]),
            (1.4, [("b", 1.0)]),
        ], "flag", None),
        ("flag.alt", "flag", "flag", (-0.4, 0.4), [
            (0.6, [("a", 1.0)]),
            (1.0, [("a", 0.5), ("b", 0.5)]),
            (1.4, [("b", 1.0)]),
        ], "flagAlt", "flag.plain"),
    ],
    # vertex, and its offset in the figure's plane, of the deform target
    "target": ("flag.plain", "ripple", {4: (0.1, 0.05), 5: (0.1, -0.05)}),
    "sequence": ("spark.plain", ["spark0", "spark1", "spark2"]),
    # attachments Blender has no object for: name, slot, and what the extension holds
    "extras": [
        ("mask", "mask", {"type": "clipping", "points": [(-0.3, 0.7), (0.3, 0.7), (0.3, 1.1), (-0.3, 1.1)], "end": "light"}),
        ("hit", "hit", {"type": "boundingBox", "points": [(-0.5, 0.0), (0.5, 0.0), (0.5, 1.6), (-0.5, 1.6)]}),
        ("muzzle", "muzzle", {"type": "point", "at": (0.0, 1.5), "angle": math.pi / 2.0}),
        ("track", "track", {"type": "path", "points": [(-0.6, 0.0), (-0.5, 0.0), (-0.4, 0.2), (-0.2, 0.4), (0.0, 0.6), (0.2, 0.8)],
                            "lengths": [0.75], "closed": False, "constantSpeed": True}),
    ],
    "skins": [
        ("plain", ["back.plain", "flag.plain", "mask", "shade.plain", "glow.plain", "light.plain", "spark.plain", "hit", "muzzle", "track"]),
        ("alt", ["flag.alt"]),
    ],
    "clips": {
        "pulse": {
            "joints": [("a", [(0, 0.0), (24, math.radians(30.0))])],
            "deform": ("flag.plain", [(0, 0.0), (24, 1.0)]),
            "shear": [("b", [(0.0, (0.3, 0.0)), (1.0, (0.0, 0.4))])],
            "inherit": [("b", [(0.0, "noRotationOrReflection"), (0.5, "normal")])],
            "colour": [("glow", [(0.0, (1.0, 1.0, 1.0, 1.0)), (1.0, (1.0, 1.0, 1.0, 0.5))])],
            "dark": [("glow", [(0.0, (0.1, 0.0, 0.2)), (1.0, (0.0, 0.3, 0.0))])],
            "sequence": [("spark.plain", [(0.0, "loop", 0, 0.1), (0.6, "hold", 2, 0.0)])],
        },
    },
}


def plane(point):
    """A point of the figure's plane in Blender's space."""
    return Vector((point[0], 0.0, point[1]))


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.frame_start = 0
    scene.frame_end = FPS


def atlas(rectangles):
    """An image of flat rectangles, packed so the exporter embeds it, and a material showing it."""
    image = bpy.data.images.new("atlas", ATLAS, ATLAS, alpha=True)
    pixels = [0.0] * (ATLAS * ATLAS * 4)
    for (x, y, width, height), colour in rectangles.values():
        for row in range(y, y + height):
            for column in range(x, x + width):
                # Blender's rows run up from the bottom
                at = ((ATLAS - 1 - row) * ATLAS + column) * 4
                pixels[at:at + 4] = [colour[0], colour[1], colour[2], 1.0]
    image.pixels.foreach_set(pixels)
    image.pack()

    material = bpy.data.materials.new("atlas")
    nodes = material.node_tree.nodes
    shader = nodes.get("Principled BSDF")
    texture = nodes.new("ShaderNodeTexImage")
    texture.image = image
    texture.interpolation = "Closest"
    material.node_tree.links.new(texture.outputs["Color"], shader.inputs["Base Color"])
    material.node_tree.links.new(texture.outputs["Alpha"], shader.inputs["Alpha"])
    return material


def uv(rectangles, name, u, v):
    """Blender's uv of the point u, v across a rectangle of the atlas, with v running down."""
    (x, y, width, height), _ = rectangles[name]
    return ((x + u * width) / ATLAS, 1.0 - (y + v * height) / ATLAS)


def armature(figure):
    data = bpy.data.armatures.new(figure["name"])
    rig = bpy.data.objects.new(figure["name"], data)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    for name, parent, head, tail in figure["joints"]:
        bone = data.edit_bones.new(name)
        bone.head = plane(head)
        bone.tail = plane(tail)
        # each bone's z faces the viewer, so every bone turns in the figure's plane
        bone.align_roll(Vector((0.0, -1.0, 0.0)))
        if parent is not None:
            bone.parent = data.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def joint_of(figure, slot):
    return next(entry["joint"] for entry in figure["slots"] if entry["name"] == slot)


def region(figure, rig, material, name, slot, centre, size, rectangle):
    """A textured plane standing on its slot's joint."""
    half = (size[0] / 2.0, size[1] / 2.0)
    corners = [(-half[0], -half[1]), (half[0], -half[1]), (half[0], half[1]), (-half[0], half[1])]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([plane(corner) for corner in corners], [], [(0, 1, 2, 3)])
    layer = mesh.uv_layers.new(name="UVMap")
    for loop, (u, v) in zip(mesh.loops, [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)]):
        layer.data[loop.index].uv = uv(figure["atlas"], rectangle, u, v)
    mesh.materials.append(material)
    mesh.update()

    item = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(item)
    item.parent = rig
    item.parent_type = "BONE"
    item.parent_bone = joint_of(figure, slot)
    bpy.context.view_layer.update()
    item.matrix_world = Matrix.Translation(plane(centre))
    return item


def skinned(figure, rig, material, name, columns, rows, rectangle):
    """A grid of the columns by the rows, each row weighted as it says, moved by the armature."""
    vertices = [plane((x, row[0])) for row in rows for x in columns]
    faces = []
    for row in range(len(rows) - 1):
        a, b = row * 2, row * 2 + 1
        faces.append((a, a + 2, b + 2, b))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    layer = mesh.uv_layers.new(name="UVMap")
    top, bottom = rows[0][0], rows[-1][0]
    for loop in mesh.loops:
        at = mesh.vertices[loop.vertex_index].co
        u = (at.x - columns[0]) / (columns[-1] - columns[0])
        v = (top - at.z) / (top - bottom)
        layer.data[loop.index].uv = uv(figure["atlas"], rectangle, u, v)
    mesh.materials.append(material)
    mesh.update()

    item = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(item)
    item.parent = rig
    for index, (_, weights) in enumerate(row for row in rows for _ in columns):
        for joint, weight in weights:
            group = item.vertex_groups.get(joint) or item.vertex_groups.new(name=joint)
            group.add([index], weight, "REPLACE")
    modifier = item.modifiers.new("Armature", "ARMATURE")
    modifier.object = rig
    return item


def target(item, name, offsets):
    """A shape key moving the given vertices by their offsets in the figure's plane."""
    item.shape_key_add(name="Basis")
    key = item.shape_key_add(name=name)
    for index, offset in offsets.items():
        key.data[index].co += plane(offset)
    return key


def nla(owner, name, made):
    """Pushes an action onto a track named for its clip, which the exporter merges by."""
    track = owner.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 0, made)
    owner.animation_data.action = None


def joint_keys(rig, name, keys):
    """An action turning bones in the figure's plane, about their own z."""
    rig.animation_data_create()
    made = bpy.data.actions.new(name + ".joints")
    rig.animation_data.action = made
    for bone, frames in keys:
        pose = rig.pose.bones[bone]
        pose.rotation_mode = "QUATERNION"
        for frame, angle in frames:
            pose.rotation_quaternion = (math.cos(angle / 2.0), 0.0, 0.0, math.sin(angle / 2.0))
            pose.keyframe_insert("rotation_quaternion", frame=frame)
        pose.rotation_quaternion = (1.0, 0.0, 0.0, 0.0)
    nla(rig, name, made)


def deform_keys(item, name, frames):
    keys = item.data.shape_keys
    keys.animation_data_create()
    made = bpy.data.actions.new(name + ".deform")
    keys.animation_data.action = made
    block = keys.key_blocks[1]
    for frame, weight in frames:
        block.value = weight
        block.keyframe_insert("value", frame=frame)
    block.value = 0.0
    nla(keys, name, made)


def mark(markers):
    """Markers on the scene's timeline, each named for the event it keys."""
    for frame, name, _ in markers:
        bpy.context.scene.timeline_markers.new(name, frame=frame)


def event_keys(events, markers):
    """The timeline's markers as V3D_rig's event keys, in the order of their times."""
    names = [event["name"] for event in events]
    overrides = {(frame, name): values for frame, name, values in markers}
    placed = sorted(bpy.context.scene.timeline_markers, key=lambda marker: marker.frame)
    return [{"time": marker.frame / FPS, "event": names.index(marker.name), **overrides[(marker.frame, marker.name)]} for marker in placed]


def build(figure):
    clear()
    material = atlas(figure["atlas"])
    rig = armature(figure)
    objects = {}
    for name, slot, _, centre, size, rectangle in figure["regions"]:
        objects[name] = region(figure, rig, material, name, slot, centre, size, rectangle)
    for name, _, _, columns, rows, rectangle, _ in figure["meshes"]:
        objects[name] = skinned(figure, rig, material, name, columns, rows, rectangle)
    if "target" in figure:
        name, key, offsets = figure["target"]
        target(objects[name], key, offsets)
    for clip, keys in figure["clips"].items():
        joint_keys(rig, clip, keys["joints"])
        if "deform" in keys:
            deform_keys(objects[keys["deform"][0]], clip, keys["deform"][1])
        mark(keys.get("markers", []))
    return OUT / figure["file"]


def export(path):
    bpy.ops.export_scene.gltf(
        filepath=str(path),
        export_format="GLB",
        export_yup=True,
        export_skins=True,
        export_animations=True,
        export_animation_mode="NLA_TRACKS",
        export_merge_animation="NLA_TRACK",
        export_morph=True,
        export_morph_normal=False,
        export_materials="EXPORT",
        export_normals=False,
    )


class Glb:
    """A .glb file whose JSON can be changed and whose buffer can be added to."""

    def __init__(self, path):
        data = path.read_bytes()
        assert data[:4] == b"glTF"
        length = struct.unpack_from("<I", data, 12)[0]
        self.json = json.loads(data[20:20 + length])
        start = 20 + length
        size = struct.unpack_from("<I", data, start)[0]
        self.binary = bytearray(data[start + 8:start + 8 + size])

    def read(self, index):
        """An accessor's elements, each a tuple of floats."""
        accessor = self.json["accessors"][index]
        view = self.json["bufferViews"][accessor["bufferView"]]
        width = COMPONENTS[accessor["type"]]
        code = FORMATS[accessor["componentType"]]
        size = struct.calcsize("<" + code) * width
        stride = view.get("byteStride", size)
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        return [struct.unpack_from("<" + code * width, self.binary, start + i * stride) for i in range(accessor["count"])]

    def overwrite(self, index, values):
        """Replaces an accessor's elements with as many of the same type."""
        accessor = self.json["accessors"][index]
        view = self.json["bufferViews"][accessor["bufferView"]]
        code = "<" + FORMATS[accessor["componentType"]] * COMPONENTS[accessor["type"]]
        stride = view.get("byteStride", struct.calcsize(code))
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        assert len(values) == accessor["count"]
        for i, value in enumerate(values):
            struct.pack_into(code, self.binary, start + i * stride, *value)

    def write(self, values, kind, component=FLOAT, bounds=False):
        """A new accessor of the values, each a tuple, and its index."""
        code = "<" + FORMATS[component] * COMPONENTS[kind]
        while len(self.binary) % 4:
            self.binary.append(0)
        offset = len(self.binary)
        for value in values:
            self.binary += struct.pack(code, *value)
        self.json["bufferViews"].append({"buffer": 0, "byteOffset": offset, "byteLength": len(self.binary) - offset})
        accessor = {"bufferView": len(self.json["bufferViews"]) - 1, "componentType": component, "count": len(values), "type": kind}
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
        total = 12 + 8 + len(text) + 8 + len(self.binary)
        out = struct.pack("<III", 0x46546C67, 2, total)
        out += struct.pack("<II", len(text), 0x4E4F534A) + text
        out += struct.pack("<II", len(self.binary), 0x004E4942) + bytes(self.binary)
        path.write_bytes(out)


def quaternion(value):
    """A glTF quaternion, x y z w, as Blender's."""
    return Quaternion((value[3], value[0], value[1], value[2]))


def gltf(value):
    return [value.x, value.y, value.z, value.w]


def local(node):
    translation = Vector(node.get("translation", [0.0, 0.0, 0.0]))
    rotation = quaternion(node.get("rotation", [0.0, 0.0, 0.0, 1.0]))
    scale = node.get("scale", [1.0, 1.0, 1.0])
    return Matrix.Translation(translation) @ rotation.to_matrix().to_4x4() @ Matrix.Diagonal((*scale, 1.0))


def reorient(glb, joints, parents):
    """Turns each joint's frame a quarter about z, so its x runs along its bone, and changes its
    children, its keys and its inverse bind matrix to keep every node where it was."""
    inverse = QUARTER.inverted()
    nodes = glb.json["nodes"]
    for index in joints:
        node = nodes[index]
        child = parents.get(index) in joints
        if "translation" in node and child:
            node["translation"] = list(inverse @ Vector(node["translation"]))
        rotation = quaternion(node.get("rotation", [0.0, 0.0, 0.0, 1.0]))
        node["rotation"] = gltf(inverse @ rotation @ QUARTER if child else rotation @ QUARTER)
        if "scale" in node:
            node["scale"] = [node["scale"][1], node["scale"][0], node["scale"][2]]
        for other in node.get("children", []):
            if other in joints:
                continue
            below = nodes[other]
            if "translation" in below:
                below["translation"] = list(inverse @ Vector(below["translation"]))
            below["rotation"] = gltf(inverse @ quaternion(below.get("rotation", [0.0, 0.0, 0.0, 1.0])))

    def change(index, path):
        """How a channel's keys change: the name of the change, or None."""
        if index not in joints or path not in ("translation", "rotation", "scale"):
            return None
        child = parents.get(index) in joints
        if path == "translation":
            return "turn" if child else None
        if path == "rotation":
            return "conjugate" if child else "follow"
        return "swap"

    def changed(how, values):
        if how == "turn":
            return [tuple(inverse @ Vector(value)) for value in values]
        if how == "conjugate":
            return [tuple(gltf(inverse @ quaternion(value) @ QUARTER)) for value in values]
        if how == "follow":
            return [tuple(gltf(quaternion(value) @ QUARTER)) for value in values]
        return [(value[1], value[0], value[2]) for value in values]

    # Blender shares an output between channels with the same keys. The first change an output
    # needs is made in place, unless a channel needs it unchanged, and any other is a copy.
    plans = []
    for animation in glb.json.get("animations", []):
        for channel in animation["channels"]:
            output = animation["samplers"][channel["sampler"]]["output"]
            plans.append((animation, channel, output, change(channel["target"].get("node"), channel["target"]["path"])))
    unchanged = {output for _, _, output, how in plans if how is None}
    made = {}
    for animation, channel, output, how in plans:
        if how is None:
            continue
        values = changed(how, glb.read(output))
        if output not in unchanged and made.setdefault(output, how) == how:
            continue
        sampler = dict(animation["samplers"][channel["sampler"]], output=glb.write(values, glb.json["accessors"][output]["type"]))
        animation["samplers"].append(sampler)
        channel["sampler"] = len(animation["samplers"]) - 1
    for output, how in made.items():
        glb.overwrite(output, changed(how, glb.read(output)))

    # a sampler whose every channel took a copy is no longer read
    for animation in glb.json.get("animations", []):
        kept = sorted({channel["sampler"] for channel in animation["channels"]})
        moved = {old: new for new, old in enumerate(kept)}
        animation["samplers"] = [animation["samplers"][old] for old in kept]
        for channel in animation["channels"]:
            channel["sampler"] = moved[channel["sampler"]]

    turn = inverse.to_matrix().to_4x4()
    for skin in glb.json.get("skins", []):
        if "inverseBindMatrices" not in skin:
            continue
        matrices = glb.read(skin["inverseBindMatrices"])
        changed = []
        for joint, values in zip(skin["joints"], matrices):
            matrix = Matrix([values[0:4], values[4:8], values[8:12], values[12:16]]).transposed()
            if joint in joints:
                matrix = turn @ matrix
            changed.append(tuple(value for column in matrix.transposed() for value in column))
        glb.overwrite(skin["inverseBindMatrices"], changed)

    for index in joints:
        rotation = nodes[index]["rotation"]
        assert abs(rotation[0]) < 1e-5 and abs(rotation[1]) < 1e-5, nodes[index]["name"] + " does not turn about z"


def use(glb, name):
    used = glb.json.setdefault("extensionsUsed", [])
    if name not in used:
        used.append(name)


def channel(glb, animation, pointer, times, values, kind, component=FLOAT, step=False):
    """A key of a property through KHR_animation_pointer."""
    samplers = animation["samplers"]
    samplers.append({
        "input": glb.write([(time,) for time in times], "SCALAR", bounds=True),
        "output": glb.write([value if isinstance(value, tuple) else (value,) for value in values], kind, component),
        "interpolation": "STEP" if step else "LINEAR",
    })
    animation["channels"].append({
        "sampler": len(samplers) - 1,
        "target": {"path": "pointer", "extensions": {"KHR_animation_pointer": {"pointer": pointer}}},
    })


def world(nodes, parents, index, root):
    """A node's matrix in the space of the node root."""
    matrix = Matrix.Identity(4)
    while index is not None and index != root:
        matrix = local(nodes[index]) @ matrix
        index = parents.get(index)
    return matrix


def finish(figure, path):
    glb = Glb(path)
    nodes = glb.json["nodes"]
    named = {node["name"]: index for index, node in enumerate(nodes)}
    parents = {child: index for index, node in enumerate(nodes) for child in node.get("children", [])}
    joints = [named[name] for name, _, _, _ in figure["joints"]]
    reorient(glb, joints, parents)
    root = named[figure["name"]]
    slots = [entry["name"] for entry in figure["slots"]]

    for name, _, head, tail in figure["joints"]:
        extension = {"length": round((Vector(tail) - Vector(head)).length, 6)}
        if name in figure.get("shear", {}):
            extension["shear"] = list(figure["shear"][name])
        if name in figure.get("inherit", {}):
            extension["inherit"] = INHERIT[figure["inherit"][name]]
        nodes[named[name]].setdefault("extensions", {})[EXTENSION] = extension

    texture = glb.json["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"]["index"]
    attachments = {}
    for name, slot, label, _, _, _ in figure["regions"]:
        attachments[name] = {"type": "region", "slot": slots.index(slot), "name": label}
    for name, slot, label, _, _, _, source in figure["meshes"]:
        if source is None:
            attachments[name] = {"type": "mesh", "slot": slots.index(slot), "name": label}
        else:
            attachments[name] = {"type": "linkedMesh", "slot": slots.index(slot), "name": label, "source": named[source], "deform": True}
    if "sequence" in figure:
        name, frames = figure["sequence"]
        regions = []
        for frame in frames:
            (x, y, width, height), _ = figure["atlas"][frame]
            regions.append({"texture": texture, "min": [x / ATLAS, y / ATLAS], "max": [(x + width) / ATLAS, (y + height) / ATLAS]})
        attachments[name]["sequence"] = {"frames": regions, "frame": 0, "mode": SEQUENCE["hold"], "delay": 0.0}

    # the attachments Blender has no object for are nodes on their slot's joint
    for name, slot, shape in figure.get("extras", []):
        joint = named[joint_of(figure, slot)]
        into = world(nodes, parents, joint, root).inverted()
        node = {"name": name}
        extension = {"type": shape["type"], "slot": slots.index(slot), "name": name}
        if "points" in shape:
            points = [tuple((into @ Vector((x, y, 0.0)))[:2]) for x, y in shape["points"]]
            extension["vertices"] = glb.write(points, "VEC2")
        if shape["type"] == "clipping":
            extension["end"] = slots.index(shape["end"])
        if shape["type"] == "path":
            extension["lengths"] = shape["lengths"]
            extension["closed"] = shape["closed"]
            extension["constantSpeed"] = shape["constantSpeed"]
        if shape["type"] == "point":
            at = into @ Matrix.Translation(Vector((*shape["at"], 0.0))) @ Matrix.Rotation(shape["angle"], 4, "Z")
            translation, rotation, _ = at.decompose()
            node["translation"] = list(translation)
            node["rotation"] = gltf(rotation)
        nodes.append(node)
        index = len(nodes) - 1
        nodes[joint].setdefault("children", []).append(index)
        parents[index] = joint
        named[name] = index
        attachments[name] = extension

    for name, extension in attachments.items():
        nodes[named[name]].setdefault("extensions", {})[EXTENSION] = extension

    # only the default skin's setup attachments show at rest
    shown = set()
    for name in figure["skins"][0][1]:
        extension = attachments[name]
        if figure["slots"][extension["slot"]].get("attachment") == extension["name"]:
            shown.add(name)
    for name in attachments:
        if name not in shown and "mesh" in nodes[named[name]]:
            nodes[named[name]]["extensions"]["KHR_node_visibility"] = {"visible": False}
            use(glb, "KHR_node_visibility")

    rig = {
        "name": figure["name"],
        "joints": joints,
        "slots": [],
        "skins": [{"name": name, "attachments": [named[item] for item in items]} for name, items in figure["skins"]],
    }
    for entry in figure["slots"]:
        slot = {"name": entry["name"], "joint": named[entry["joint"]], "attachment": entry["attachment"]}
        if "dark" in entry:
            slot["dark"] = list(entry["dark"])
        if "blend" in entry:
            slot["blend"] = entry["blend"]
        rig["slots"].append(slot)
    if "events" in figure:
        rig["events"] = figure["events"]
    glb.json.setdefault("extensions", {})[EXTENSION] = {"rigs": [rig]}
    use(glb, EXTENSION)

    clips = {animation["name"]: animation for animation in glb.json["animations"]}
    for clip, keys in figure["clips"].items():
        animation = clips[clip]
        slot = "/extensions/" + EXTENSION + "/rigs/0/slots/{}/"
        for name, frames in keys.get("visible", []):
            channel(glb, animation, "/nodes/{}/extensions/KHR_node_visibility/visible".format(named[name]),
                    [t for t, _ in frames], [v for _, v in frames], "SCALAR", UNSIGNED_BYTE, step=True)
        for name, frames in keys.get("order", []):
            channel(glb, animation, slot.format(slots.index(name)) + "order", [t for t, _ in frames], [v for _, v in frames], "SCALAR", BYTE, step=True)
        for name, frames in keys.get("colour", []):
            channel(glb, animation, slot.format(slots.index(name)) + "color", [t for t, _ in frames], [v for _, v in frames], "VEC4")
        for name, frames in keys.get("dark", []):
            channel(glb, animation, slot.format(slots.index(name)) + "dark", [t for t, _ in frames], [v for _, v in frames], "VEC3")
        joint = "/nodes/{}/extensions/" + EXTENSION + "/"
        for name, frames in keys.get("shear", []):
            channel(glb, animation, joint.format(named[name]) + "shear", [t for t, _ in frames], [v for _, v in frames], "VEC2")
        for name, frames in keys.get("inherit", []):
            channel(glb, animation, joint.format(named[name]) + "inherit", [t for t, _ in frames], [INHERIT[v] for _, v in frames], "SCALAR", UNSIGNED_BYTE, step=True)
        for name, frames in keys.get("sequence", []):
            at = joint.format(named[name]) + "sequence/"
            times = [frame[0] for frame in frames]
            channel(glb, animation, at + "mode", times, [SEQUENCE[frame[1]] for frame in frames], "SCALAR", UNSIGNED_BYTE, step=True)
            channel(glb, animation, at + "frame", times, [frame[2] for frame in frames], "SCALAR", UNSIGNED_BYTE, step=True)
            channel(glb, animation, at + "delay", times, [frame[3] for frame in frames], "SCALAR", step=True)
        if "markers" in keys:
            # the timeline is the scene's, so its markers are one clip's only when there is one
            assert len(figure["clips"]) == 1
            animation.setdefault("extensions", {})[EXTENSION] = {"rigs": [{"events": event_keys(figure["events"], keys["markers"])}]}
        if any(entry["target"]["path"] == "pointer" for entry in animation["channels"]):
            use(glb, "KHR_animation_pointer")

    glb.save(path)
    print("wrote " + str(path))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for figure in (FIGURE, EFFECTS):
        path = build(figure)
        export(path)
        finish(figure, path)


main()
