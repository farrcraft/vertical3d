/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Values.h"

#include <algorithm>
#include <cmath>

namespace v3d::animation::constraint {

float Values::weight() const {
    if (numbers.empty() || !std::isfinite(numbers[WEIGHT])) {
        return 0.0F;
    }
    return std::clamp(numbers[WEIGHT], 0.0F, 1.0F);
}

bool Values::on() const {
    return !switches.empty() && switches[ON];
}

};  // namespace v3d::animation::constraint
