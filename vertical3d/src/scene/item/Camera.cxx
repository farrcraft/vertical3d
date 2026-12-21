/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Camera.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "Item.h"

namespace v3d::editor::scene::item {

/**
 **/
bool Camera::Lens::valid() const {
    constexpr float straightAngle = 180.0F;
    return std::isfinite(fov) && std::isfinite(extent) && std::isfinite(clipping.x) && std::isfinite(clipping.y) &&
        fov > 0.0F && fov < straightAngle && extent > 0.0F && clipping.x > 0.0F && clipping.y > clipping.x;
}

/**
 **/
Camera::Lens Camera::Lens::clamped() const {
    constexpr float straightAngle = 180.0F;
    const float least = std::numeric_limits<float>::min();
    const auto finite = [](float value, float fallback) { return std::isfinite(value) ? value : fallback; };
    Lens made = *this;
    made.fov = std::clamp(finite(fov, defaultFov), least, std::nextafter(straightAngle, 0.0F));
    made.extent = std::max(finite(extent, 1.0F), least);
    made.clipping.x = std::clamp(finite(clipping.x, defaultNear), least, std::numeric_limits<float>::max() / 2.0F);
    made.clipping.y = std::max(finite(clipping.y, defaultFar), std::nextafter(made.clipping.x, std::numeric_limits<float>::max()));
    return made;
}

/**
 **/
float acrossShorter(float vertical, float aspect) {
    if (aspect > 0.0F && aspect < 1.0F) {
        return 2.0F * std::atan(std::tan(vertical / 2.0F) * aspect);
    }
    return vertical;
}

/**
 **/
float vertical(float shorter, float aspect) {
    if (aspect > 0.0F && aspect < 1.0F) {
        return 2.0F * std::atan(std::tan(shorter / 2.0F) / aspect);
    }
    return shorter;
}

/**
 **/
Camera::Camera() {
}

/**
 **/
Item::Kind Camera::kind() const noexcept {
    return KIND;
}

/**
 **/
const Camera::Lens& Camera::lens() const noexcept {
    return lens_;
}

/**
 **/
void Camera::lens(const Lens& lens) noexcept {
    lens_ = lens;
    changed();
}

};  // namespace v3d::editor::scene::item
