/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/resource/MeshRegistry.h>

#include <cstdint>

#include <glm/mat4x4.hpp>

namespace v3d::render::realtime::entity::internal {

/**
 * An entity about to be drawn: its entry, where it stands, where its palette starts, and
 * what the scene's outline is multiplied by for it.
 **/
struct Placed final {
    const resource::MeshRegistry::Entry* entry;
    glm::mat4 model;
    uint32_t firstJoint;
    float outline;
};

};  // namespace v3d::render::realtime::entity::internal
