/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Weighed.h"

#include <api/interchange/mesh/Influence.h>

#include <cstddef>

namespace v3d::interchange::rig::write {

void Weighed::add(const mesh::Influences& influences) {
    for (std::size_t each = 0; each < MOST; each++) {
        // glTF asks that a place with no weight name joint zero
        const bool given = each < influences.size();
        joints.push_back(given ? static_cast<float>(influences[each].joint) : 0.0F);
        weights.push_back(given ? influences[each].weight : 0.0F);
    }
}

};  // namespace v3d::interchange::rig::write
