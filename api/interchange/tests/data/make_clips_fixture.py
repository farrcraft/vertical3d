"""Generate clips.glb: two actions of one rig, built by Blender and written by its own exporter as an
animation each, so the reader is asserted against what a real exporter writes. The scene runs at 24
frames a second.

  Rig   an armature of two bones, Lower at the origin and Upper a unit above it, each a unit long.
  Walk  Lower turns about its x axis from 0 degrees at frame 0 to 30 at frame 12, and Upper from 0
        to -20 at frame 24, in straight lines.
  Run   Lower turns from 0 degrees at frame 0 to 60 at frame 6, and Upper not at all.

Each action is on a track of the rig's own. Blender exports a track as an animation with the track's
name, sampled on every frame.

Run with Blender 5.3 from the root of the tree:
  blender --background --factory-startup --python api/interchange/tests/data/make_clips_fixture.py
"""

import math
import pathlib

import bpy

GLB = pathlib.Path(__file__).resolve().parent / "clips.glb"
WALK = {"Lower": ((0, 0.0), (12, 30.0)), "Upper": ((0, 0.0), (24, -20.0))}
RUN = {"Lower": ((0, 0.0), (6, 60.0))}


def armature():
    data = bpy.data.armatures.new("RigBones")
    rig = bpy.data.objects.new("Rig", data)
    bpy.context.scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    above = None
    for height, name in enumerate(("Lower", "Upper")):
        bone = data.edit_bones.new(name)
        bone.head = (0.0, 0.0, float(height))
        bone.tail = (0.0, 0.0, float(height + 1))
        bone.parent = above
        above = bone
    bpy.ops.object.mode_set(mode="OBJECT")
    for bone in rig.pose.bones:
        bone.rotation_mode = "XYZ"
    return rig


def act(rig, name, turns):
    rig.animation_data_create()
    action = bpy.data.actions.new(name)
    rig.animation_data.action = action
    for bone, keys in turns.items():
        for frame, degrees in keys:
            rig.pose.bones[bone].rotation_euler = (math.radians(degrees), 0.0, 0.0)
            rig.pose.bones[bone].keyframe_insert("rotation_euler", frame=frame)
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    for point in curve.keyframe_points:
                        point.interpolation = "LINEAR"
    track = rig.animation_data.nla_tracks.new()
    track.name = name
    track.strips.new(name, 0, action)
    rig.animation_data.action = None
    for bone in rig.pose.bones:
        bone.rotation_euler = (0.0, 0.0, 0.0)


for thing in list(bpy.data.objects):
    bpy.data.objects.remove(thing, do_unlink=True)
rig = armature()
act(rig, "Walk", WALK)
act(rig, "Run", RUN)
scene = bpy.context.scene
scene.render.fps = 24
scene.frame_start = 0
scene.frame_end = 24
scene.frame_set(0)
bpy.ops.export_scene.gltf(
    filepath=str(GLB),
    export_format="GLB",
    export_yup=True,
    export_animations=True,
    export_animation_mode="NLA_TRACKS",
)
print("wrote", GLB)
