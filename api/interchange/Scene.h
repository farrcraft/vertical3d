/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Keys.h>
#include <api/interchange/clip/Clip.h>
#include <api/interchange/constraint/Constraints.h>
#include <api/interchange/figure/Figure.h>
#include <api/interchange/figure/Look.h>
#include <api/interchange/skin/Skin.h>
#include <api/material/Material.h>

#include <vector>

#include "Camera.h"
#include "Channel.h"
#include "Curves.h"
#include "Image.h"
#include "Light.h"
#include "Mesh.h"
#include "Node.h"
#include "WeightKeys.h"

/**
 * Scenes read from and written to files in no format's terms: nodes, polygon meshes, cameras,
 * lights, curves, materials, keys, clips, constraints, skins, the shapes a mesh deforms to, and
 * cut-out figures.
 **/
namespace v3d::interchange {

/**
 * A scene in no format's terms, read from a file or made to be written to one. Up is +y, and
 * every length is in metres.
 *
 * materials holds each material as the editor does, with OpenPBR Surface as its surface. Its
 * textures name a file by its whole path, or one of images by its name.
 *
 * weightKeys holds the keyed weights of a mesh's targets, once at most for a node, apart from
 * channels, since a node has as many weights as its mesh has targets.
 *
 * channels and weightKeys are the keys of the scene's own timeline. clips holds each named set of
 * keys that plays apart from it, such as a walk.
 *
 * constraints holds what poses nodes after their keys have, and constraintKeys the keys that the
 * scene's own timeline has of it.
 *
 * figures holds each cut-out figure as the engine's rig. Its joints are nodes, whose keys are in
 * the figure's clips and not in channels.
 *
 * looks holds, for each material that a part of a figure wears when the figure is written as
 * meshes, what the material cannot say itself. Only the USD writer reads it.
 **/
struct Scene {
    /**
     * How fast the keys were set, and the time the scene plays over.
     *
     * rate is the frames a second the keys were set on, and zero when the file does not say, as a
     * glTF file does not. start and end are the times of the first and last frame, in seconds.
     **/
    struct Timeline {
        float rate = 0.0F;
        float start = 0.0F;
        float end = 0.0F;
    };

    std::vector<Node> nodes;
    std::vector<Mesh> meshes;
    std::vector<skin::Skin> skins {};
    std::vector<Camera> cameras;
    std::vector<Light> lights;
    std::vector<Curves> curves;
    std::vector<Channel> channels;
    std::vector<WeightKeys> weightKeys;
    std::vector<clip::Clip> clips {};
    constraint::Constraints constraints {};
    v3d::animation::constraint::Keys constraintKeys {};
    std::vector<v3d::material::Material> materials;
    std::vector<Image> images;
    Timeline timeline;
    std::vector<figure::Figure> figures {};
    std::vector<figure::Look> looks {};
};

};  // namespace v3d::interchange
