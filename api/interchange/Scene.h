/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/material/Material.h>

#include <vector>

#include "Camera.h"
#include "Channel.h"
#include "Curves.h"
#include "Image.h"
#include "Light.h"
#include "Mesh.h"
#include "Node.h"

/**
 * Scenes read from and written to files in no format's terms: nodes, polygon meshes, cameras,
 * lights, curves, materials and keys.
 **/
namespace v3d::interchange {

/**
 * A scene in no format's terms, read from a file or made to be written to one. Up is +y, and
 * every length is in metres.
 *
 * materials holds each material as the editor does, with OpenPBR Surface as its surface. Its
 * textures name a file by its whole path, or one of images by its name.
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
    std::vector<Camera> cameras;
    std::vector<Light> lights;
    std::vector<Curves> curves;
    std::vector<Channel> channels;
    std::vector<v3d::material::Material> materials;
    std::vector<Image> images;
    Timeline timeline;
};

};  // namespace v3d::interchange
