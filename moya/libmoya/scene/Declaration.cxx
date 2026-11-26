/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/scene/Declaration.h>

#include <api/type/Failure.h>
#include <moya/libmoya/scene/Value.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>

namespace v3d::moya::scene {

const char * name(Interpolation interpolation) {
    switch (interpolation) {
        case Interpolation::Constant: return "constant";
        case Interpolation::Uniform: return "uniform";
        case Interpolation::Varying: return "varying";
        case Interpolation::Vertex: return "vertex";
        case Interpolation::FaceVarying: return "facevarying";
    }
    return "unknown";
}

std::expected<void, v3d::type::Failure> Declaration::admits(const Value & value) const {
    if (width == 0 || width > kMostWidth || (width != 1 && type != Type::Float)) {
        return v3d::type::fail("parameter " + name + " is of a width a " + scene::name(type) + " cannot have");
    }
    if (value.size() % width != 0) {
        return v3d::type::fail("parameter " + name + " holds floats that do not make whole elements of " + std::to_string(width));
    }
    if (count != kAny && value.size() != static_cast<std::size_t>(count) * width) {
        return v3d::type::fail("parameter " + name + " holds " + std::to_string(count) + " elements, not " + std::to_string(value.size() / width));
    }
    if (choices.empty()) {
        return {};
    }
    for (const std::string & chosen : value.stringArray()) {
        if (std::find(choices.begin(), choices.end(), chosen) == choices.end()) {
            return v3d::type::fail("parameter " + name + " cannot be " + chosen);
        }
    }
    return {};
}

};  // namespace v3d::moya::scene
