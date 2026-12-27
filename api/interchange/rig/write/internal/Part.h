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
};

};  // namespace v3d::interchange::rig::write::internal
