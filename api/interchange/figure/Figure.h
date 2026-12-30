/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>

#include <cstddef>
#include <vector>

/**
 * The cut-out figures of a scene.
 **/
namespace v3d::interchange::figure {

/**
 * A cut-out figure: the engine's rig, and the clips that play it, each by its name.
 *
 * Each joint of the rig is a node of the scene as well, where it stands in the rig's setup pose, so
 * that other nodes can hang from it. The clips alone hold its keys. The rig's attachments are no
 * nodes and no meshes.
 *
 * The textures the rig's images name are files by their whole paths, or images of the scene by
 * their names, as a material's are.
 **/
struct Figure final {
    v3d::animation::rig::Rig rig;
    std::vector<v3d::animation::rig::Clip> clips;
    std::vector<std::size_t> joints;  /**< the node of each of the rig's joints, by its index in the scene **/
};

};  // namespace v3d::interchange::figure
