"""Generate attributes.glb and attributes.usda: one mesh holding every attribute the readers take,
built by Blender and written by its own glTF and USD exporters, so the readers are asserted
against what real exporters write.

  Block  a unit cube at the origin, its mesh BlockMesh. Every face is smooth, and the four edges
         round its top face are sharp, so the top is lit flat and the sides curve. It has two
         UV sets: UVMap, the cube's own layout, and Detail, the same layout halved. A colour
         Paint on its corners gives each face one colour, the face's outward axis made
         positive: the +x face is (1, 0, 0) and the -z face (0, 0, 1), with an alpha of 1. The
         four edges round its bottom face have a crease of 0.5, and the point at (-0.5, -0.5,
         -0.5) a crease of 1.

Blender's crease runs from 0 to 1, and each exporter writes what it writes of it. glTF has no
creases.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/interchange/tests/data/make_attributes_fixture.py
"""

import pathlib

import bpy
import bmesh

HERE = pathlib.Path(__file__).resolve().parent
GLB = HERE / "attributes.glb"
USDA = HERE / "attributes.usda"


def clear():
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing, do_unlink=True)
    for mesh in list(bpy.data.meshes):
        bpy.data.meshes.remove(mesh)


def build():
    bpy.ops.mesh.primitive_cube_add(size=1.0)
    block = bpy.context.active_object
    block.name = "Block"
    mesh = block.data
    mesh.name = "BlockMesh"

    mesh.shade_smooth()
    sharp = mesh.attributes.new("sharp_edge", "BOOLEAN", "EDGE")
    crease = mesh.attributes.new("crease_edge", "FLOAT", "EDGE")
    for edge in mesh.edges:
        ends = [mesh.vertices[index].co for index in edge.vertices]
        if all(point.z > 0.0 for point in ends):
            sharp.data[edge.index].value = True
        if all(point.z < 0.0 for point in ends):
            crease.data[edge.index].value = 0.5
    corner = mesh.attributes.new("crease_vert", "FLOAT", "POINT")
    for vertex in mesh.vertices:
        if vertex.co.x < 0.0 and vertex.co.y < 0.0 and vertex.co.z < 0.0:
            corner.data[vertex.index].value = 1.0

    detail = mesh.uv_layers.new(name="Detail")
    first = mesh.uv_layers["UVMap"]
    for loop in range(len(mesh.loops)):
        detail.data[loop].uv = first.data[loop].uv * 0.5
    mesh.uv_layers.active = first

    paint = mesh.color_attributes.new("Paint", "FLOAT_COLOR", "CORNER")
    for polygon in mesh.polygons:
        normal = polygon.normal
        colour = (abs(normal.x), abs(normal.y), abs(normal.z), 1.0)
        for loop in polygon.loop_indices:
            paint.data[loop].color = colour
    mesh.color_attributes.active_color = paint


def export():
    bpy.ops.export_scene.gltf(
        filepath=str(GLB),
        export_format="GLB",
        export_yup=True,
        export_apply=False,
        export_texcoords=True,
        export_normals=True,
        export_vertex_color="ACTIVE",
        export_all_vertex_colors=True,
        export_materials="NONE",
        export_animations=False,
    )
    bpy.ops.wm.usd_export(
        filepath=str(USDA),
        export_materials=False,
        export_uvmaps=True,
        export_normals=True,
        convert_world_material=False,
        author_blender_name=False,
        export_subdivision="BEST_MATCH",
    )


clear()
build()
export()
print("wrote", GLB, "and", USDA)
