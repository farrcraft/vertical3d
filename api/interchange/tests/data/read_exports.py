"""Record what Blender reads from the glTF and USD the writers export, so a case holds what another
tool sees to the scene that was written.

The exports are blender.glb and blender.usda, which the case in api/interchange/usd/tests/
BlenderTest.cxx writes in its written directory. For each, blender_reads.json has

  materials  the Principled BSDF's inputs of each: a number, a colour, or for one a texture feeds
             the name of its image.
  faces      the name of the material on each face of each mesh, by the name of its object.

Run the case, and then Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/interchange/tests/data/read_exports.py -- \
      out/build/x64-Debug/api/interchange/usd/tests/written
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


def scene_of(path):
    clear()
    if path.suffix == ".glb":
        bpy.ops.import_scene.gltf(filepath=str(path))
    else:
        bpy.ops.wm.usd_import(filepath=str(path))
    faces = {}
    for each in sorted(bpy.data.objects, key=lambda each: each.name):
        if each.type == "MESH":
            slots = [slot.material.name if slot.material else None for slot in each.material_slots]
            faces[each.name] = [slots[face.material_index] if slots else None for face in each.data.polygons]
    names = sorted({name for each in faces.values() for name in each if name})
    return {"materials": {name: material_of(bpy.data.materials[name]) for name in names}, "faces": faces}


folder = pathlib.Path(sys.argv[sys.argv.index("--") + 1]).resolve()
read = {name: scene_of(folder / name) for name in ("blender.glb", "blender.usda")}
(HERE / "blender_reads.json").write_text(json.dumps(read, indent=1) + "\n", encoding="utf-8", newline="\n")
