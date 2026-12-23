"""Generate the texture set the editor's robot example wears, baked onto the robot's UVs and
written to data/scripts/examples/robot, where robot.ts reads it.

  Robot_base_color.png          teal paint worn to steel on the edges, a cream band, a dark chest
                                panel, and bare steel on the neck, the thruster and the hands
  Robot_base_metalness.png      1 where the steel is bare
  Robot_specular_roughness.png  smoother steel, rougher grooves
  Robot_geometry_normal.png     panel grooves and bolts, in the OpenGL convention
  Robot_emission_color.png      the chest panel's lamp and its three bars

The names are those of Substance 3D Painter's OpenPBR export: the set's name, then OpenPBR's name
of the input. A color is sRGB and any other image is data. The body and the arms are painted. The
head, the antenna and the tip have UVs on the same sheet, which are left the color of the paint.

The UVs are read from demos/diorama/data/models/robot.glb, the editor's export of the example. The
export holds this set too, but its UVs do not depend on it. After a change to the robot's shape or
its UVs, run the example, copy its robot.glb over that file, run this, and run the example again.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python vertical3d/tests/fixtures/make_robot_textures.py
"""

import pathlib
import struct
import zlib

import bpy
import mathutils
import numpy

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[2]
GLB_IN = ROOT / "demos" / "diorama" / "data" / "models" / "robot.glb"
OUT = HERE.parent.parent / "data" / "scripts" / "examples" / "robot"

SIZE = 1024
# the islands stand nine texels apart, so a margin of four never reaches another part's
MARGIN = 4

PAINT = (0.02, 0.2, 0.23)
CREAM = (0.75, 0.68, 0.52)
STEEL = (0.5, 0.51, 0.53)
PANEL = (0.015, 0.017, 0.02)
LAMP = (0.05, 0.75, 1.0)


class Value:
    """A number a shader works out for each texel, written with Python's operators."""

    def __init__(self, tree, socket):
        self.tree = tree
        self.socket = socket

    def math(self, operation, *others, clamp=False):
        node = self.tree.nodes.new("ShaderNodeMath")
        node.operation = operation
        node.use_clamp = clamp
        for place, given in enumerate((self, *others)):
            if isinstance(given, Value):
                self.tree.links.new(given.socket, node.inputs[place])
            else:
                node.inputs[place].default_value = given
        return Value(self.tree, node.outputs[0])

    def __add__(self, other):
        return self.math("ADD", other)

    def __sub__(self, other):
        return self.math("SUBTRACT", other)

    def __mul__(self, other):
        return self.math("MULTIPLY", other)

    def __abs__(self):
        return self.math("ABSOLUTE")

    def min(self, other):
        return self.math("MINIMUM", other)

    def max(self, other):
        return self.math("MAXIMUM", other)

    def flipped(self):
        """One minus the number."""
        return self * -1.0 + 1.0

    def above(self, edge, soft=0.0005):
        """1 above an edge and 0 below it, softened across a little either side."""
        return ((self - edge) * (0.5 / soft)).math("ADD", 0.5, clamp=True)

    def below(self, edge, soft=0.0005):
        return self.above(edge, soft).flipped()

    def within(self, low, high):
        return self.above(low) * self.below(high)

    def groove(self, at, half=0.004):
        """1 along a line, falling to 0 at half its width away."""
        return (abs(self - at) * (-1.0 / half)).math("ADD", 1.0, clamp=True)


class Paint:
    """A material that shows one channel of a part's surface at a time, for the bake to read."""

    def __init__(self, name):
        self.material = bpy.data.materials.new(name)
        self.material.use_nodes = True
        self.tree = self.material.node_tree
        self.tree.nodes.clear()
        coordinates = self.tree.nodes.new("ShaderNodeTexCoord")
        self.place = coordinates.outputs["Object"]
        split = self.tree.nodes.new("ShaderNodeSeparateXYZ")
        self.tree.links.new(self.place, split.inputs[0])
        self.x, self.y, self.z = (Value(self.tree, socket) for socket in split.outputs)
        self.out = self.tree.nodes.new("ShaderNodeOutputMaterial")
        self.emission = self.tree.nodes.new("ShaderNodeEmission")
        self.target = self.tree.nodes.new("ShaderNodeTexImage")
        self.tree.nodes.active = self.target

    def noise(self, scale):
        node = self.tree.nodes.new("ShaderNodeTexNoise")
        node.inputs["Scale"].default_value = scale
        node.inputs["Detail"].default_value = 1.0
        self.tree.links.new(self.place, node.inputs["Vector"])
        return Value(self.tree, node.outputs[0])

    def mixed(self, *layers):
        """Colors laid one over another, each where its mask is 1. The first has no mask."""
        socket = None
        for color, mask in layers:
            if socket is None:
                node = self.tree.nodes.new("ShaderNodeRGB")
                node.outputs[0].default_value = (*color, 1.0)
                socket = node.outputs[0]
                continue
            node = self.tree.nodes.new("ShaderNodeMix")
            node.data_type = "RGBA"
            sockets = [each for each in node.inputs if each.enabled]
            self.tree.links.new(mask.socket, sockets[0])
            self.tree.links.new(socket, sockets[1])
            sockets[2].default_value = (*color, 1.0)
            socket = next(each for each in node.outputs if each.enabled)
        return socket

    def shows(self, socket):
        self.tree.links.new(socket, self.emission.inputs["Color"])
        self.tree.links.new(self.emission.outputs[0], self.out.inputs["Surface"])

    def raised(self, height):
        """Shade the surface by a height in metres."""
        bump = self.tree.nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 1.0
        bump.inputs["Distance"].default_value = 1.0
        self.tree.links.new(height.socket, bump.inputs["Height"])
        shader = self.tree.nodes.new("ShaderNodeBsdfDiffuse")
        self.tree.links.new(bump.outputs[0], shader.inputs["Normal"])
        self.tree.links.new(shader.outputs[0], self.out.inputs["Surface"])


def worn(paint, half):
    """Where the paint has worn off the edges of a box of some half sizes."""
    x, y, z = (abs(axis) - size for axis, size in zip((paint.x, paint.y, paint.z), half))
    # two of the three are near 0 along an edge, so the middle one is
    edge = x.min(y).max(x.max(y).min(z))
    return (edge + paint.noise(9.0) * 0.024).above(0.003, 0.0015)


def surface(paint, steel, band, panel, lamp, grooves, bolts):
    """The five channels of a painted part, from where each thing on it is."""
    metal = steel * panel.flipped()
    grooves = grooves * metal.flipped()
    dark = grooves * 0.7
    roughness = paint.noise(5.0) * 0.12 + 0.36
    roughness = roughness * metal.flipped() + metal * 0.3
    roughness = roughness.max(grooves * 0.75).max(panel * 0.55)
    return {
        "base_color": paint.mixed((PAINT, None), (CREAM, band), (STEEL, metal), (PANEL, panel), (PANEL, dark)),
        "base_metalness": metal.socket,
        "specular_roughness": roughness.socket,
        "emission_color": paint.mixed(((0.0, 0.0, 0.0), None), (LAMP, lamp)),
        "geometry_normal": grooves * -0.003 + bolts,
    }


def body():
    paint = Paint("Body")
    x, y, z = abs(paint.x), paint.y, paint.z
    # the front faces +y, and the chest panel is set 0.04 into it
    panel = x.below(0.302) * abs(z).below(0.377) * y.within(0.2, 0.298)
    steel = worn(paint, (0.4, 0.3, 0.5)).max(abs(z).above(0.502))
    band = z.within(-0.47, -0.41)
    # the lamp is a ring round a disc, with three bars beneath it
    reach = (x * x + (z - 0.12) * (z - 0.12)).math("SQRT")
    lamp = reach.below(0.07, 0.002).max(reach.within(0.095, 0.11))
    for at in (-0.08, -0.15, -0.22):
        lamp = lamp.max(x.below(0.14) * z.within(at - 0.015, at + 0.015))
    lamp = lamp * panel
    # the sides and the back are cut into plates, and the front only at the panel
    plates = z.groove(0.25).max(z.groove(-0.15)).max(abs(paint.y).groove(0.0)).max(x.groove(0.2))
    grooves = plates * y.below(0.299) * abs(z).below(0.499)
    # a bolt at each corner of the front, a dome 12 mm across
    away = ((x - 0.35) * (x - 0.35) + (abs(z) - 0.425) * (abs(z) - 0.425)).math("SQRT")
    dome = (away * away * -1.0 + 0.012**2).max(0.0).math("SQRT")
    return paint, surface(paint, steel, band, panel, lamp, grooves, dome * y.above(0.299))


def arm():
    paint = Paint("Arm")
    nowhere = paint.x * 0.0
    steel = worn(paint, (0.1, 0.1, 0.3)).max(paint.z.below(-0.302))
    band = paint.z.within(-0.25, -0.19)
    grooves = paint.z.groove(0.18).max(paint.z.groove(0.14)) * abs(paint.z).below(0.299)
    return paint, surface(paint, steel, band, nowhere, nowhere, grooves, nowhere)


# each image, the space it is in, how many channels it is written with, and what fills the sheet
# where no part is
IMAGES = {
    "base_color": ("sRGB", 3, PAINT),
    "base_metalness": ("Non-Color", 1, (0.0, 0.0, 0.0)),
    "specular_roughness": ("Non-Color", 1, (0.42, 0.42, 0.42)),
    "geometry_normal": ("Non-Color", 3, (0.5, 0.5, 1.0)),
    "emission_color": ("sRGB", 3, (0.0, 0.0, 0.0)),
}


def bake(parts):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    # the samples only smooth the edges, since nothing here is lit
    scene.cycles.samples = 16
    scene.render.bake.margin = MARGIN
    scene.render.bake.margin_type = "EXTEND"
    scene.render.bake.use_clear = False
    for name, (space, channels, fill) in IMAGES.items():
        image = bpy.data.images.new(name, SIZE, SIZE, alpha=False)
        image.colorspace_settings.name = space
        color = mathutils.Color(fill)
        image.generated_color = (*(color.from_scene_linear_to_srgb() if space == "sRGB" else color), 1.0)
        for thing, (paint, surfaces) in parts:
            paint.target.image = image
            if name == "geometry_normal":
                paint.raised(surfaces[name])
            else:
                paint.shows(surfaces[name])
            bpy.ops.object.select_all(action="DESELECT")
            thing.select_set(True)
            bpy.context.view_layer.objects.active = thing
            bpy.ops.object.bake(type="NORMAL" if name == "geometry_normal" else "EMIT")
        write(image, channels, OUT / f"Robot_{name}.png")


def write(image, channels, path):
    """Write an 8-bit PNG of one channel or three, as Painter does."""
    texels = numpy.empty(SIZE * SIZE * 4, dtype=numpy.float32)
    image.pixels.foreach_get(texels)
    bytes_ = numpy.rint(numpy.clip(texels.reshape(SIZE, SIZE, 4), 0.0, 1.0) * 255.0).astype(numpy.uint8)
    # Blender's first row is the bottom one and a PNG's the top
    rows = bytes_[::-1, :, :channels].reshape(SIZE, SIZE * channels)
    # each row is written as its difference from the row above
    above = numpy.vstack((numpy.zeros((1, rows.shape[1]), dtype=numpy.uint8), rows[:-1]))
    lines = numpy.hstack((numpy.full((SIZE, 1), 2, dtype=numpy.uint8), rows - above))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 0 if channels == 1 else 2, 0, 0, 0)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(lines.tobytes(), 9)) + chunk(b"IEND", b"")
    )
    print("wrote", path)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(GLB_IN))
    # the bake reads a part as it stands, so its keys do not matter
    painted = {"Body": body(), "ArmLeft": arm()}
    painted["ArmRight"] = painted["ArmLeft"]
    parts = []
    for name, made in painted.items():
        thing = bpy.data.objects[name]
        thing.data.materials.clear()
        thing.data.materials.append(made[0].material)
        parts.append((thing, made))
    OUT.mkdir(parents=True, exist_ok=True)
    bake(parts)


main()
