/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/outline/Settings.h>

#include <optional>

namespace v3d::editor::command::figure::mesh {

/**
 * How closely a mesh follows its image, and how many points it has inside.
 **/
struct Outlining final {
    v3d::image::outline::Settings outline{};    /**< in pixels of the image **/
    /**
     * How far apart the points added inside are, in the space of the slot's joint, or nothing to
     * add none.
     **/
    std::optional<float> spacing{};
};

};  // namespace v3d::editor::command::figure::mesh
