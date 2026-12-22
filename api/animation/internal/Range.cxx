/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Range.h"

#include <algorithm>
#include <cmath>

#include "Numbers.h"

namespace v3d::animation::internal {

float Range::mapped(float value, bool clamp) const {
    const float width = inputEnd - inputStart;
    float share = width == 0.0F ? 0.0F : (value - inputStart) / width;
    if (clamp) {
        share = std::clamp(share, 0.0F, 1.0F);
    }
    return outputStart + ((outputEnd - outputStart) * share);
}

float Range::turned(float angle) const {
    const float middle = (inputStart + inputEnd) * 0.5F;
    return middle + shortest(angle - middle);
}

};  // namespace v3d::animation::internal
