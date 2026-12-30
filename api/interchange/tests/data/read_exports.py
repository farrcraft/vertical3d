"""Record what Blender reads from the glTF and USD the writers export, so a case holds what another
tool sees to the scene that was written.

The exports are blender.glb and blender.usda, which the case in api/interchange/usd/tests/
BlenderTest.cxx writes in its written directory. For each, blender_reads.json has

  materials  the Principled BSDF's inputs of each: a number, a colour, or for one a texture feeds
             the name of its image.
  faces      the name of the material on each face of each mesh, by the name of its object.

The exports whose meshes deform are blender_shapes.glb and blender_shapes.usda, and blender_shapes.json
has for each mesh of those, by the name of its object

  keys       the names of its shape keys.
  points     where each of its points is, in the axes of the scene that was written, at the frames
             the case checks. Blender turns both formats from y up to its own z up, so the points
             are turned back.

The case in api/interchange/gltf/tests/SkinTest.cxx writes blender_skins.glb, whose mesh follows
joints, and blender_skins.json has the same for it. The one in api/interchange/usd/tests/
UsdSkinTest.cxx writes blender_skins.usda and blender_skins_top.usda, and blender_skins_usd.json has
the same for them.

The case in vertical3d/tests/scene/exchange/drawn/DrawnTest.cxx writes blender_figure.usda, a cut-out
figure as meshes. blender_figure.json has the materials and the faces of it, and its keys and points
as shapes. That suite keeps it as vertical3d/tests/fixtures/blender_drawn.json.

Each of these is recorded from the directory given when it holds the exports. Run the cases, and then
Blender 5.3 from the root of the tree, once for each directory:
  blender --background --factory-startup --python api/interchange/tests/data/read_exports.py -- \
      out/build/x64-Debug/api/interchange/usd/tests/written
  blender --background --factory-startup --python api/interchange/tests/data/read_exports.py -- \
      out/build/x64-Debug/api/interchange/gltf/tests/written
"""

import json
import pathlib
import sys

import bpy

HERE = pathlib.Path(__file__).resolve().parent
INPUTS = [
    "Base Color", "Metallic", "Roughness", "IOR", "Alpha", "Normal", "Coat Weight", "Coat Roughness",
    "Emission Color", "Emission Strength", "Transmission Weight",
]
FRAMES = [0, 18, 24]


def clear():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def image_of(node, seen):
    """The name of the image that feeds a node, through any nodes between them."""
    if node in seen:
        return None
    seen.add(node)
    if node.type == "TEX_IMAGE":
        # Blender numbers a second image of one name
        return pathlib.PurePath(node.image.filepath or node.image.name).name.split(".")[0]
    for entry in node.inputs:
        for link in entry.links:
            found = image_of(link.from_node, seen)
            if found:
                return found
    return None


def value_of(entry):
    if entry.is_linked:
        return image_of(entry.links[0].from_node, set())
    value = entry.default_value
    return round(value, 4) if isinstance(value, float) else [round(each, 4) for each in value][:3]


def material_of(material):
    surface = next(node for node in material.node_tree.nodes if node.type == "BSDF_PRINCIPLED")
    return {name: value_of(surface.inputs[name]) for name in INPUTS}


def load(path):
    clear()
    if path.suffix == ".glb":
        bpy.ops.import_scene.gltf(filepath=str(path))
    else:
        bpy.ops.wm.usd_import(filepath=str(path))


def scene_of(path):
    load(path)
    faces = {}
    for each in sorted(bpy.data.objects, key=lambda each: each.name):
        if each.type == "MESH":
            slots = [slot.material.name if slot.material else None for slot in each.material_slots]
            faces[each.name] = [slots[face.material_index] if slots else None for face in each.data.polygons]
    names = sorted({name for each in faces.values() for name in each if name})
    return {"materials": {name: material_of(bpy.data.materials[name]) for name in names}, "faces": faces}


def points_of(shown, graph):
    """The points of an object as Blender shows them, in the scene's axes."""
    seen = shown.evaluated_get(graph)
    places = [seen.matrix_world @ vertex.co for vertex in seen.data.vertices]
    # the sum gives a zero with no sign
    return [[round(each, 5) + 0.0 for each in (place.x, place.z, -place.y)] for place in places]


def shapes_of(path):
    load(path)
    # the importer adds a mesh to draw its bones with
    shapes = {bone.custom_shape for each in bpy.data.objects if each.pose for bone in each.pose.bones}
    meshes = [each for each in bpy.data.objects if each.type == "MESH" and each not in shapes]
    shown = {each.name: each for each in sorted(meshes, key=lambda each: each.name)}
    read = {}
    for name, each in shown.items():
        keys = each.data.shape_keys
        read[name] = {"keys": [key.name for key in keys.key_blocks] if keys else [], "points": {}}
    for frame in FRAMES:
        bpy.context.scene.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        for name, each in shown.items():
            read[name]["points"][str(frame)] = points_of(each, graph)
    return read


def figure_of(path):
    return {**scene_of(path), "shapes": shapes_of(path)}


def record(name, read, exports):
    if not all((folder / export).exists() for export in exports):
        return
    recorded = {export: read(folder / export) for export in exports}
    (HERE / name).write_text(json.dumps(recorded, indent=1) + "\n", encoding="utf-8", newline="\n")


folder = pathlib.Path(sys.argv[sys.argv.index("--") + 1]).resolve()
record("blender_reads.json", scene_of, ("blender.glb", "blender.usda"))
record("blender_shapes.json", shapes_of, ("blender_shapes.glb", "blender_shapes.usda"))
record("blender_skins.json", shapes_of, ("blender_skins.glb",))
record("blender_skins_usd.json", shapes_of, ("blender_skins.usda", "blender_skins_top.usda"))
record("blender_figure.json", figure_of, ("blender_figure.usda",))
