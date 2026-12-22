/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Values.h"

#include <api/animation/internal/Numbers.h>

namespace v3d::animation::constraint {

float Values::weight() const {
    return numbers.empty() ? 0.0F : internal::held(numbers[WEIGHT]);
}

bool Values::on() const {
    return !switches.empty() && switches[ON];
}

};  // namespace v3d::animation::constraint
