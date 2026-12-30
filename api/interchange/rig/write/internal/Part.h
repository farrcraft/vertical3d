/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace v3d::interchange::rig::write::internal {

/**
 * An attachment that was written, as one slot shows it by one name.
 **/
struct Part final {
    std::uint32_t attachment{ 0 };  /**< into the rig's attachments **/
    std::uint16_t slot{ 0 };
    std::string name{};             /**< among the slot's names **/
    std::size_t node{ 0 };
    bool shown{ false };            /**< whether the figure shows it at rest **/

    /**
     * Whether some point of a mesh is weighted to the joint of this slot because no joint weighted
     * it. A mesh linked to it from a slot on another joint would move with the wrong one.
     **/
    bool leans{ false };
    bool alone{ false };            /**< whether it is a linked mesh written as a mesh of its own **/
};

};  // namespace v3d::interchange::rig::write::internal
