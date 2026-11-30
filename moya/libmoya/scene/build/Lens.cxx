/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lens.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <array>

namespace v3d::moya::scene::build {

Parameters Lens::parameters() const {
    Parameters made;
    const bool orthographic = projection == Projection::Orthographic;
    if (projection) {
        made.emplace_back("projection", Value::string(orthographic ? "orthographic" : "perspective"));
    }
    if (fov && !orthographic) {
        made.emplace_back("fov", Value::number(*fov));
    }
    if (screen) {
        const std::array<float, 4> & window = *screen;
        made.emplace_back("screen", Value::floats({ window[0], window[1], window[2], window[3] }));
    }
    if (clipping) {
        made.emplace_back("near", Value::number(clipping->x));
        made.emplace_back("far", Value::number(clipping->y));
    }
    if (focus) {
        made.emplace_back("fstop", Value::number(focus->fstop));
        made.emplace_back("focalLength", Value::number(focus->focalLength));
        made.emplace_back("focalDistance", Value::number(focus->focalDistance));
    }
    if (shutter) {
        made.emplace_back("shutter", Value::floats({ shutter->x, shutter->y }));
    }
    return made;
}

};  // namespace v3d::moya::scene::build
