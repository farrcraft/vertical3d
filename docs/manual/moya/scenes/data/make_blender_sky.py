"""Generate sky.exr: a clear sky without its sun's disc, rendered from Blender's procedural sky,
for a dome light in the manual's pictures. The sky is Blender's own model, so the image carries no licence of
a photograph.

  Sky     Blender's multiple scattering sky, its sun 30 degrees above the horizon
  Image   1024 by 512 in latitude and longitude, RGB at half float, in linear Rec. 709

The middle of the image faces the sun, and its top is straight up. In a dome light's own space,
the sun is towards +z and up is +y. Below the horizon is the dark ground the model gives.

The sun's disc is left out, since a path meets a disc half a degree across only by chance, and
the sun a mirror or glass sends onto a floor then sparkles. A scene gives the sun as a distant
light of no angle instead, 30 degrees up towards the image's middle, of intensity 4.69 and colour
[1 0.82 0.583]. That is the irradiance the disc gives a surface facing it, at the same strength.

The sky is rendered at a strength of 1/32, at which the disc's brightest texel was about 46000,
within half float. The sky beside the horizon is about 0.45. A dome light of intensity 1 gives a
level floor an irradiance of about 0.4, and the sun about 1.9 more.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python docs/manual/moya/scenes/data/make_blender_sky.py
"""

import math
import pathlib
import tempfile

import bpy

OUT = pathlib.Path(__file__).resolve().parent / "sky.exr"
WIDTH = 1024
HEIGHT = 512
STRENGTH = 1.0 / 32.0
SUN_ELEVATION = 30.0

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.device = "CPU"
scene.cycles.samples = 64
scene.cycles.seed = 0
scene.cycles.use_denoising = False
scene.render.resolution_x = WIDTH
scene.render.resolution_y = HEIGHT
scene.render.resolution_percentage = 100

world = bpy.data.worlds.new("Sky")
scene.world = world
nodes = world.node_tree.nodes
sky = nodes.new("ShaderNodeTexSky")
sky.sky_type = "MULTIPLE_SCATTERING"
sky.sun_disc = False
sky.sun_elevation = math.radians(SUN_ELEVATION)
sky.sun_rotation = 0.0
background = nodes["Background"]
background.inputs["Strength"].default_value = STRENGTH
world.node_tree.links.new(sky.outputs["Color"], background.inputs["Color"])

# An equirectangular camera at the origin, looking along Blender's +y with +z up. Its image's
# middle faces where the sun is at a rotation of 0.
camera = bpy.data.cameras.new("Camera")
camera.type = "PANO"
camera.panorama_type = "EQUIRECTANGULAR"
viewer = bpy.data.objects.new("Camera", camera)
viewer.rotation_euler = (math.pi / 2.0, 0.0, 0.0)
scene.collection.objects.link(viewer)
scene.camera = viewer

scene.view_settings.view_transform = "Standard"
settings = scene.render.image_settings
settings.file_format = "OPEN_EXR"
settings.color_mode = "RGB"
settings.color_depth = "16"
settings.exr_codec = "ZIP"

# A render writes the date and the time it took into the file's header, which would change its
# bytes on every run. The render goes to a scratch file, and a new image of the same pixels, which
# carries none of the render's details, is saved as the sky.
with tempfile.TemporaryDirectory() as scratch:
    rendered = pathlib.Path(scratch) / "render.exr"
    scene.render.filepath = str(rendered)
    bpy.ops.render.render(write_still=True)
    read = bpy.data.images.load(str(rendered))
    copy = bpy.data.images.new("Sky", WIDTH, HEIGHT, alpha=False, float_buffer=True)
    copy.colorspace_settings.name = read.colorspace_settings.name
    copy.pixels.foreach_set(read.pixels[:])
    copy.save_render(str(OUT), scene=scene)
    bpy.data.images.remove(read)

print(f"wrote {OUT}")
