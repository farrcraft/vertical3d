/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Influence.h"

#include <algorithm>
#include <cmath>

namespace v3d::interchange::mesh {

void addInfluence(Influences* influences, const Influence& influence) {
    if (!std::isfinite(influence.weight) || influence.weight <= 0.0F) {
        return;
    }
    const auto at = std::ranges::lower_bound(*influences, influence.joint, {}, &Influence::joint);
    if (at != influences->end() && at->joint == influence.joint) {
        at->weight += influence.weight;
        return;
    }
    influences->insert(at, influence);
}

};  // namespace v3d::interchange::mesh
