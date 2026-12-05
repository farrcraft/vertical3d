/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Light.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "Item.h"

#include <glm/gtc/constants.hpp>

namespace v3d::editor::scene::item {

/**
 **/
bool Light::Emission::valid() const {
    const bool finite = std::isfinite(colour.r) && std::isfinite(colour.g) && std::isfinite(colour.b) &&
        std::isfinite(intensity) && std::isfinite(cone) && std::isfinite(delta);
    return finite && colour.r >= 0.0F && colour.g >= 0.0F && colour.b >= 0.0F && intensity >= 0.0F &&
        cone > 0.0F && cone < glm::pi<float>() && delta >= 0.0F && delta <= cone;
}

/**
 **/
Light::Emission Light::Emission::clamped() const {
    const auto finite = [](float value, float fallback) { return std::isfinite(value) ? value : fallback; };
    const auto lit = [&finite](float value) { return std::max(finite(value, 1.0F), 0.0F); };
    Emission made = *this;
    made.colour = glm::vec3(lit(colour.r), lit(colour.g), lit(colour.b));
    made.intensity = lit(intensity);
    made.cone = std::clamp(finite(cone, defaultCone), std::numeric_limits<float>::min(), std::nextafter(glm::pi<float>(), 0.0F));
    made.delta = std::clamp(finite(delta, defaultDelta), 0.0F, made.cone);
    return made;
}

/**
 **/
Light::Light() {
}

/**
 **/
Item::Kind Light::kind() const noexcept {
    return KIND;
}

/**
 **/
const Light::Emission& Light::emission() const noexcept {
    return emission_;
}

/**
 **/
void Light::emission(const Emission& emission) noexcept {
    emission_ = emission;
    changed();
}

};  // namespace v3d::editor::scene::item
