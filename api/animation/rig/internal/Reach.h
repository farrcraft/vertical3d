/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace v3d::animation::rig::internal {

/**
 * How much of a clip shows on each joint, and on each slot by the joint it stands on.
 **/
struct Reach final {
    const std::vector<float>* mask{ nullptr };  /**< a weight for each joint, 0 past its end, or null for every joint in full **/
    float weight{ 1.0F };                       /**< from 0 to 1, for every joint **/

    float joint(std::size_t index) const {
        if (mask == nullptr) {
            return weight;
        }
        const float masked = index < mask->size() ? (*mask)[index] : 0.0F;
        return std::isfinite(masked) ? std::clamp(masked, 0.0F, 1.0F) * weight : 0.0F;
    }

    float slot(const Rig& rig, std::size_t index) const {
        if (mask == nullptr) {
            return weight;
        }
        return index < rig.slots.size() ? joint(rig.slots[index].joint) : 0.0F;
    }
};

};  // namespace v3d::animation::rig::internal
