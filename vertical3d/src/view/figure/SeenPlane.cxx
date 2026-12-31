/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SeenPlane.h"

#include <api/type/camera/Camera.h>

#include <optional>

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

/**
 **/
SeenPlane::SeenPlane(const v3d::type::camera::Camera& camera, const glm::vec4& region, const glm::mat4& world) :
    camera_(camera),
    world_(world),
    inverse_(glm::inverse(world)),
    viewport_{ static_cast<int>(region.x), static_cast<int>(region.y), static_cast<int>(region.z), static_cast<int>(region.w) } {
    plane_.calculate(glm::vec3(world[3]), glm::vec3(world[3] + world[0]), glm::vec3(world[3] + world[1]));
}

/**
 **/
std::optional<glm::vec2> SeenPlane::at(const glm::vec2& position) const {
    return camera_.pick(position, viewport_.data(), plane_).transform([this](const glm::vec3& met) { return glm::vec2(inverse_ * glm::vec4(met, 1.0F)); });
}

/**
 **/
glm::vec3 SeenPlane::world(const glm::vec2& place) const {
    return { world_ * glm::vec4(place, 0.0F, 1.0F) };
}

/**
 **/
std::optional<float> SeenPlane::away(const glm::vec2& place, const glm::vec2& position) const {
    return camera_.screenPoint(world(place), viewport_.data()).transform([&position](const glm::vec3& seen) {
        return glm::distance(glm::vec2(seen), position);
    });
}

};  // namespace v3d::editor::view::figure
