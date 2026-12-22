"""Generate materials.glb, materials.gltf with its textures, materials.usda and materials.usdz: a
mesh with two materials on its faces and a row of tiles, one for each part of a material that
Blender's exporters write, so the readers are asserted against what real exporters write.

  Pair    a unit cube whose +z face is Brass and whose other faces are Paint.
  Paint   a base colour of (0.8, 0.1, 0.05) and a roughness of 0.4.
  Brass   a metal of (0.9, 0.7, 0.3) with a roughness of 0.25.
  Lobes   one plane for each of the materials below, in a row along x.
  Mapped  textures on the base colour, metallic and roughness, normal and emission. The base
          colour's UVs are scaled by (2, 3), turned by 30 degrees and moved by (0.25, 0.5), and
          its image is clamped to its edge. The normal map has a strength of 0.5.
  Glass   transmission of 0.9 with an ior of 1.45, a dispersion of 0.2 and a volume that absorbs.
  Coated  a coat of 0.8 with a roughness of 0.1.
  Cloth   a sheen of (0.6, 0.5, 0.4) with a roughness of 0.35.
  Brushed an anisotropy of 0.7 on a metal.
  Tinted  a specular tint of (0.9, 0.8, 0.7) and a specular level of 0.3.
  Lamp    an emission of (1, 0.5, 0.25) with a strength of 4.
  Leaf    a base texture whose alpha masks the surface.

Each texture is four pixels of a plain colour. materials.glb and materials.usdz hold them within
themselves, and the others name them in textures.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/interchange/tests/data/make_materials_fixture.py
"""

import math
import pathlib

import bpy

HERE = pathlib.Path(__file__).resolve().parent
TEXTURES = HERE / "textures"


def clear():
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh)
    for material in list(bpy.data.materials):
        bpy.data.materials.remove(material)


def image(name, colour, data=False):
    made = bpy.data.images.new(name, 2, 2, alpha=len(colour) == 4 and colour[3] < 1.0)
    if data:
        made.colorspace_settings.name = "Non-Color"
    pixel = list(colour) + [1.0] * (4 - len(colour))
    made.pixels = pixel * 4
    made.filepath_raw = str(TEXTURES / (name + ".png"))
    made.file_format = "PNG"
    made.save()
    return made


def material(name):
    made = bpy.data.materials.new(name)
    made.use_nodes = True
    return made, made.node_tree.nodes["Principled BSDF"]


def plain(name, **inputs):
    made, surface = material(name)
    for key, value in inputs.items():
        surface.inputs[key.replace("_", " ")].default_value = value
    return made


def textured(tree, held):
    node = tree.nodes.new("ShaderNodeTexImage")
    node.image = held
    return node


def mapped():
    made, surface = material("Mapped")
    tree = made.node_tree
    link = tree.links.new

    base = textured(tree, image("base", (0.8, 0.4, 0.2)))
    base.extension = "EXTEND"
    uvs = tree.nodes.new("ShaderNodeUVMap")
    uvs.uv_map = "UVMap"
    placed = tree.nodes.new("ShaderNodeMapping")
    placed.inputs["Scale"].default_value = (2.0, 3.0, 1.0)
    placed.inputs["Rotation"].default_value = (0.0, 0.0, math.radians(30.0))
    placed.inputs["Location"].default_value = (0.25, 0.5, 0.0)
    link(uvs.outputs["UV"], placed.inputs["Vector"])
    link(placed.outputs["Vector"], base.inputs["Vector"])
    link(base.outputs["Color"], surface.inputs["Base Color"])

    packed = textured(tree, image("packed", (1.0, 0.5, 0.75), data=True))
    split = tree.nodes.new("ShaderNodeSeparateColor")
    link(packed.outputs["Color"], split.inputs["Color"])
    link(split.outputs["Green"], surface.inputs["Roughness"])
    link(split.outputs["Blue"], surface.inputs["Metallic"])

    bumps = textured(tree, image("bumps", (0.5, 0.5, 1.0), data=True))
    normal = tree.nodes.new("ShaderNodeNormalMap")
    normal.inputs["Strength"].default_value = 0.5
    link(bumps.outputs["Color"], normal.inputs["Color"])
    link(normal.outputs["Normal"], surface.inputs["Normal"])

    glow = textured(tree, image("glow", (0.2, 0.4, 0.8)))
    link(glow.outputs["Color"], surface.inputs["Emission Color"])
    surface.inputs["Emission Strength"].default_value = 1.0
    return made


def leaf():
    made, surface = material("Leaf")
    tree = made.node_tree
    base = textured(tree, image("leaf", (0.1, 0.6, 0.1, 0.5)))
    above = tree.nodes.new("ShaderNodeMath")
    above.operation = "ROUND"
    tree.links.new(base.outputs["Color"], surface.inputs["Base Color"])
    tree.links.new(base.outputs["Alpha"], above.inputs[0])
    tree.links.new(above.outputs["Value"], surface.inputs["Alpha"])
    return made


def glass():
    made = plain("Glass", Transmission_Weight=0.9, IOR=1.45, Roughness=0.0)
    tree = made.node_tree
    volume = tree.nodes.new("ShaderNodeVolumeAbsorption")
    volume.inputs["Color"].default_value = (0.2, 0.8, 0.6, 1.0)
    volume.inputs["Density"].default_value = 2.0
    tree.links.new(volume.outputs["Volume"], tree.nodes["Material Output"].inputs["Volume"])
    # the exporter reads a volume's thickness from a group of this name
    group = bpy.data.node_groups.new("glTF Material Output", "ShaderNodeTree")
    thickness = group.interface.new_socket("Thickness", socket_type="NodeSocketFloat")
    thickness.default_value = 0.0
    held = tree.nodes.new("ShaderNodeGroup")
    held.node_tree = group
    held.inputs["Thickness"].default_value = 0.4
    return made


def build():
    bpy.ops.mesh.primitive_cube_add(size=1.0)
    pair = bpy.context.active_object
    pair.name = "Pair"
    pair.data.name = "PairMesh"
    pair.data.materials.append(plain("Paint", Base_Color=(0.8, 0.1, 0.05, 1.0), Roughness=0.4))
    pair.data.materials.append(plain("Brass", Base_Color=(0.9, 0.7, 0.3, 1.0), Metallic=1.0, Roughness=0.25))
    for face in pair.data.polygons:
        face.material_index = 1 if face.normal.z > 0.5 else 0

    row = [
        mapped(),
        glass(),
        plain("Coated", Coat_Weight=0.8, Coat_Roughness=0.1),
        plain("Cloth", Sheen_Weight=1.0, Sheen_Tint=(0.6, 0.5, 0.4, 1.0), Sheen_Roughness=0.35),
        plain("Brushed", Metallic=1.0, Roughness=0.3, Anisotropic=0.7),
        plain("Tinted", Specular_Tint=(0.9, 0.8, 0.7, 1.0), Specular_IOR_Level=0.3),
        plain("Lamp", Emission_Color=(1.0, 0.5, 0.25, 1.0), Emission_Strength=4.0),
        leaf(),
    ]
    for index, each in enumerate(row):
        bpy.ops.mesh.primitive_plane_add(size=1.0, location=(1.5 * (index + 1), 0.0, 0.0))
        tile = bpy.context.active_object
        tile.name = each.name + "Tile"
        tile.data.name = each.name + "Mesh"
        tile.data.materials.append(each)


def export():
    for form, name in (("GLB", "materials.glb"), ("GLTF_SEPARATE", "materials.gltf")):
        bpy.ops.export_scene.gltf(filepath=str(HERE / name), export_format=form, export_texture_dir="textures", export_yup=True)
    for name in ("materials.usda", "materials.usdz"):
        bpy.ops.wm.usd_export(
            filepath=str(HERE / name),
            generate_preview_surface=True,
            generate_materialx_network=name == "materials.usdz",
            export_textures_mode="KEEP" if name.endswith("usda") else "NEW",
            relative_paths=True,
            convert_world_material=False,
        )


TEXTURES.mkdir(exist_ok=True)
clear()
build()
export()
