"""Generate fire.vdb: a fire simulated by Blender's own Mantaflow, for the volumes picture in the
manual.

  Domain  a gas domain two units on a side, from z zero to two, at a resolution of 96, its
          vorticity 0.3
  Flow    a sphere of a quarter unit's radius, low in the domain, that lets fire and smoke in

The simulation runs for 15 frames, and the cache's last frame is kept. The file holds two of
Mantaflow's grids: density, the smoke, and flame, the fire's reaction from zero to one. Each is
placed in Blender's world, which is z up.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python docs/manual/moya/scenes/data/make_blender_fire.py
"""

import pathlib
import tempfile

import bpy
import openvdb

OUT = pathlib.Path(__file__).resolve().parent / "fire.vdb"
FRAMES = 15
GRIDS = ("density", "flame")

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.frame_start = 1
scene.frame_end = FRAMES

with tempfile.TemporaryDirectory() as cache:
    bpy.ops.mesh.primitive_cube_add(size=2.0, location=(0.0, 0.0, 1.0))
    domain = bpy.context.active_object
    domain.name = "Domain"
    fluid = domain.modifiers.new("Fluid", "FLUID")
    fluid.fluid_type = "DOMAIN"
    settings = fluid.domain_settings
    settings.domain_type = "GAS"
    settings.resolution_max = 96
    settings.vorticity = 0.3
    settings.cache_type = "ALL"
    settings.cache_data_format = "OPENVDB"
    settings.cache_directory = cache
    settings.cache_frame_start = 1
    settings.cache_frame_end = FRAMES

    bpy.ops.mesh.primitive_uv_sphere_add(radius=0.25, location=(0.0, 0.0, 0.4))
    flow = bpy.context.active_object
    flow.name = "Flow"
    source = flow.modifiers.new("Fluid", "FLUID")
    source.fluid_type = "FLOW"
    source.flow_settings.flow_type = "BOTH"
    source.flow_settings.flow_behavior = "INFLOW"

    bpy.context.view_layer.objects.active = domain
    domain.select_set(True)
    with bpy.context.temp_override(object=domain, active_object=domain, scene=scene):
        bpy.ops.fluid.bake_all()
    # the cache holds every grid of the simulation, so the two the picture reads are written alone
    grids = openvdb.readAll(str(pathlib.Path(cache) / "data" / f"fluid_data_{FRAMES:04d}.vdb"))[0]
    openvdb.write(str(OUT), grids=[grid for grid in grids if grid.name in GRIDS])

print(f"wrote {OUT}")
