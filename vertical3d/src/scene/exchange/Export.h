/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Scene.h>
#include <vertical3d/src/scene/Scene.h>

#include <functional>
#include <string>
#include <vector>

#include "Baking.h"

namespace v3d::editor::scene::exchange {

/**
 * Gives the whole path of an image file, from the path a scene names it by.
 **/
using Locate = std::function<std::string(const std::string& path)>;

/**
 * A scene as an interchange scene, ready for a writer, with what it could not hold.
 **/
struct Export final {
    v3d::interchange::Scene scene;
    /**
     * What the scene held that the interchange scene cannot, one line each.
     **/
    std::vector<std::string> notes;
    /**
     * The deformers that were baked, one line each.
     **/
    std::vector<std::string> baked{};
};

/**
 * Make an interchange scene from a scene, the reverse of importScene(), so that importing it
 * gives the scene back.
 *
 * Each item becomes one node, parents before their children, keeping its name, its flags, its
 * placement and its rotation order. A mesh item's node names a mesh, a camera's a camera, a
 * light's a light and a curve item's curves, and a group's and a joint's name nothing.
 * A joint's node stands where its rest and its pose put it, and so do its keys. Items that share a
 * geometry and wear the same materials name one mesh. An editor camera or light points along +z,
 * and a file's along -z, so each one is turned half a turn about its own y, and its children are
 * turned back.
 *
 * A mesh's faces are wound counter-clockwise. Each corner carries the normal it is lit by. Each
 * UV and colour layer is carried on the part it is held on, the first of each kind first, and
 * the creases on the edges and points that hold them. Every other layer on points, faces or
 * corners is carried among the mesh's others, and one on edges is left out with a note. A target is
 * written only where an item blends with it, and a held shape is not written.
 *
 * Every material of the scene is written, with each texture's file by its whole path. A mesh has
 * its geometry's slots, each with the material the item gives it, and each face is in its own.
 *
 * A camera's lens is given for a picture of the render's size. Its angle of view runs from the
 * bottom of the picture to the top, and an orthographic one sees the render's width.
 *
 * A key on a frame is put at that frame over the timeline's rate, in seconds. Each part of an
 * item that a curve drives becomes one channel: its translation, its rotation, its scale, its
 * lens's angle, extent and clipping, or its emission's colour, intensity and cone. A channel is
 * keyed as its curves are when it can be. Every curve of more than one key must have its keys
 * on the same frames, and the part must be a sum of its curves' values. Every part is such a sum
 * but a rotation and the angle of a picture taller than it is wide. Step keys are then a step
 * channel, linear ones a linear channel, and any mix of linear and Bezier keys a cubic spline
 * channel, a linear key's tangents along its line. Otherwise, and for every rotation, the
 * channel is the part's value on every frame from its first key to its last, as linear keys. A
 * rotation is a quaternion, which turns the short way between frames.
 *
 * A skin that runs after a mesh item's other deformers is written as a skin that names the joints'
 * nodes. So is one with only blend shapes after it, which shape::beneath() puts beneath it, and a
 * note says how far the mesh then is from the editor's. In a format that is given points at each
 * frame it is so only when what is baked beneath it does not move. A format that has only the
 * linear method is given a dual quaternion skin as a linear one, and a note says how far apart the
 * two are.
 *
 * A mesh item's other deformers are written as Deformation says. A blend shape is a target with its
 * weight where it can be. Any other is baked into the mesh, into its points at each frame or into
 * fitted targets, and the item then has a mesh of its own. A skin that is not written as one is
 * baked in the same way, and its joints are written all the same.
 *
 * A figure is written as a cut-out rig where the format holds one, and as meshes where it does
 * not. The rig is the one the views draw, and each image file is named by its whole path. The
 * joints' nodes stand at the setup pose. Their keys are one clip of the figure, measured in the
 * parent's space, and no channels of the scene. A part of a joint that is posed and not keyed has
 * one key. A file's time starts at 0, so keys before it are left out, and the part is then sampled
 * from there. The skin a figure wears is not written, and a note says so.
 *
 * A figure as meshes is a node for each part it shows, beneath the figure's and beside the nodes of
 * its joints. The parts are those it shows at each frame of the timeline. A part follows its joint
 * by keys of its node. One that joints weight has a skin of their nodes. Where neither puts it in
 * its place, as with a joint that is sheared, its points are keyed at each frame. A part under a
 * clip has the shape the clip leaves. When the clip moves on the part, that is the shape at the
 * first frame that leaves any. Each part has the material a render of the scene gives it, a plainer
 * one for tools without MaterialX, and its place in the draw order. One note for each figure says
 * what that leaves out.
 *
 * Every length is put into metres from the scene's unit.
 *
 * @param baking what the format that is written can hold of a scene
 * @param locate where the images of figures are, or nothing when each path the scene names one by
 *        is whole or from the working directory
 **/
Export exportScene(const Scene& scene, const Baking& baking, const Locate& locate = {});

};  // namespace v3d::editor::scene::exchange
