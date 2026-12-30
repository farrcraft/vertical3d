/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::interchange::rig::write::internal {

/**
 * An angle at a time, and how fast it turns there in radians a second.
 **/
struct Turn final {
    float time{ 0.0F };
    float in{ 0.0F };
    float angle{ 0.0F };
    float out{ 0.0F };
};

};  // namespace v3d::interchange::rig::write::internal
