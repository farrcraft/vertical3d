/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Picture.h"

#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <cstdint>

namespace v3d::moya::scene::build {

Parameters Picture::parameters() const {
    Parameters made;
    if (resolution) {
        made.emplace_back("resolution", Value::integers({ resolution->x, resolution->y }));
    }
    if (pixelAspect) {
        made.emplace_back("pixelAspect", Value::number(*pixelAspect));
    }
    if (samples) {
        made.emplace_back("samples", Value::integer(static_cast<std::int32_t>(samples->x * samples->y)));
    }
    if (denoise) {
        made.emplace_back("denoise", Value::integer(*denoise ? 1 : 0));
    }
    if (device) {
        made.emplace_back("device", Value::string(*device));
    }
    return made;
}

};  // namespace v3d::moya::scene::build
