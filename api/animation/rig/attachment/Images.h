/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

namespace v3d::animation::rig::attachment {

/**
 * The images an attachment shows: one, or a sequence shown in turn.
 **/
struct Images final {
    std::vector<std::uint32_t> images;  /**< into the rig's images **/
    std::uint32_t setup{ 0 };            /**< the one shown when no sequence track says otherwise **/
};

};  // namespace v3d::animation::rig::attachment
