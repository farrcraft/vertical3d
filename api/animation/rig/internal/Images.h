/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>

#include <variant>

namespace v3d::animation::rig::internal {

/**
 * @return the images an attachment shows, or null for one that is not drawn
 **/
inline const attachment::Images* imagesOf(const Attachment& shown) {
    if (const attachment::Region* region = std::get_if<attachment::Region>(&shown)) {
        return &region->images;
    }
    if (const attachment::Mesh* mesh = std::get_if<attachment::Mesh>(&shown)) {
        return &mesh->images;
    }
    if (const attachment::LinkedMesh* linked = std::get_if<attachment::LinkedMesh>(&shown)) {
        return &linked->images;
    }
    return nullptr;
}

};  // namespace v3d::animation::rig::internal
