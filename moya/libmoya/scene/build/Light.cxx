/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Light.h"

#include <moya/libmoya/scene/Placement.h>
#include <moya/libmoya/scene/Value.h>
#include <moya/libmoya/scene/build/Parameters.h>

#include <algorithm>
#include <string>

#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::scene::build {

namespace {

/** A normalised point's radiant intensity is its emission over this. **/
constexpr float kPointShare = 4.0F;

};  // namespace

std::string Light::kind() const {
    return type == Type::Distant ? "distantLight" : "sphereLight";
}

glm::mat4 Light::placement() const {
    // a point light has no direction, so it looks down z from where it is
    return aimed(from, type == Type::Point ? from + glm::vec3(0.0F, 0.0F, 1.0F) : to);
}

Parameters Light::parameters() const {
    if (type == Type::Distant) {
        return { { "colour", Value::colour(colour) }, { "intensity", Value::number(intensity) }, { "angle", Value::number(0.0F) } };
    }
    Parameters made { { "colour", Value::colour(colour) }, { "radius", Value::number(0.0F) }, { "normalize", Value::integer(1) },
        { "intensity", Value::number(kPointShare * intensity) } };
    if (type == Type::Spot) {
        made.emplace_back("coneAngle", Value::number(glm::degrees(cone)));
        made.emplace_back("coneSoftness", Value::number(cone > 0.0F ? std::clamp(delta / cone, 0.0F, 1.0F) : 0.0F));
    }
    return made;
}

};  // namespace v3d::moya::scene::build
