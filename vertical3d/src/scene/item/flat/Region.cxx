/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Region.h"

#include <cmath>
#include <initializer_list>

namespace v3d::editor::scene::item::flat {

/**
 **/
bool Region::valid() const noexcept {
    for (const float each : { translation.x, translation.y, rotation, scale.x, scale.y, size.x, size.y, colour.r, colour.g, colour.b, colour.a }) {
        if (!std::isfinite(each)) {
            return false;
        }
    }
    return size.x > 0.0F && size.y > 0.0F && shown < images.size();
}

};  // namespace v3d::editor::scene::item::flat
