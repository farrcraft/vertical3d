/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/interchange/rig/Rigs.h>
#include <api/interchange/rig/internal/RigNodes.h>

#include <map>
#include <string>
#include <vector>

namespace v3d::interchange::rig::internal {

/**
 * The rigs of a file, and what is needed to finish them.
 **/
struct RigFile final {
    std::vector<v3d::animation::rig::Rig> rigs;
    std::vector<RigNodes> nodes;                                 /**< by rig **/
    std::vector<std::vector<v3d::animation::rig::Clip>> clips;  /**< by rig **/

    /**
     * The images the rigs name that are stored inside the file, by the name the rigs give
     * their texture.
     **/
    std::map<std::string, const cgltf_image*> embedded;

    /**
     * What the file held that the rigs leave out.
     **/
    std::vector<Rigs::Note> notes;
};

};  // namespace v3d::interchange::rig::internal
