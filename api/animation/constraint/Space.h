/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::animation::constraint {

/**
 * What a joint's place is measured from, when a constraint reads or poses it.
 **/
enum class Space : std::uint8_t {
    World,  /**< the skeleton's or the rig's own space **/
    Local   /**< the joint's parent **/
};

};  // namespace v3d::animation::constraint
