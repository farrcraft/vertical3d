/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Facing.h"

#include <api/animation/rig/Part.h>
#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <optional>

#include "Posed.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

namespace {

/**
 * How far the eye is from the figure, as far as the Front view's is from the origin.
 **/
constexpr float DISTANCE = 10.0F;

/**
 * How much more than the figure the view shows, and half the least height it shows.
 **/
constexpr float MARGIN = 1.2F;
constexpr float LEAST = 0.1F;

/**
 * Half the height shown of a figure that has no parts.
 **/
constexpr float EMPTY = 2.0F;

/**
 * How nearly a figure has to face front to be seen in the Front view.
 **/
constexpr float SAME = 0.9999F;

/**
 * A figure's right, its up and the way it faces, in the world, or nothing for one scaled to
 * nothing.
 **/
std::optional<glm::mat3> wayOf(const Posed& posed) {
    const glm::vec3 up = glm::normalize(glm::vec3(posed.world[1]));
    const glm::vec3 across = glm::cross(glm::vec3(posed.world[0]), up);
    const float length = glm::length(across);
    if (!(length > 0.0F)) {
        return std::nullopt;
    }
    // a mirrored figure is still seen from the side its z points to
    const float side = glm::dot(across, glm::vec3(posed.world[2])) < 0.0F ? -1.0F : 1.0F;
    const glm::vec3 out = across * (side / length);
    return glm::mat3(glm::cross(up, out), up, out);
}

};  // namespace

/**
 **/
bool facesFront(const Posed& posed) {
    const std::optional<glm::mat3> way = wayOf(posed);
    return way && (*way)[2].z > SAME && (*way)[1].y > SAME;
}

/**
 **/
bool face(ViewPort* view, const Posed& posed) {
    const std::optional<glm::mat3> way = wayOf(posed);
    if (!way) {
        return false;
    }
    const glm::vec3 right = (*way)[0];
    const glm::vec3 up = (*way)[1];
    const glm::vec3 out = (*way)[2];
    const glm::vec3 origin(posed.world[3]);
    glm::vec2 low(0.0F);
    glm::vec2 high(0.0F);
    bool any = false;
    for (const v3d::animation::rig::Part& part : posed.parts) {
        for (const glm::vec2& position : part.positions) {
            const glm::vec3 point = glm::vec3(posed.world * glm::vec4(position, 0.0F, 1.0F)) - origin;
            const glm::vec2 seen(glm::dot(point, right), glm::dot(point, up));
            low = any ? glm::min(low, seen) : seen;
            high = any ? glm::max(high, seen) : seen;
            any = true;
        }
    }
    const glm::vec2 middle = (low + high) / 2.0F;
    const glm::vec2 half = (high - low) / 2.0F;
    v3d::type::camera::Profile& profile = view->camera()->profile();
    const float aspect = profile.pixelAspect() > 0.0F ? profile.pixelAspect() : 1.0F;
    const glm::vec3 at = origin + (right * middle.x) + (up * middle.y);
    profile.orthographic(true);
    profile.orthoZoom(any ? std::max(std::max(half.y, half.x / aspect) * MARGIN, LEAST) : EMPTY);
    profile.eye(at + (out * DISTANCE));
    profile.up(up);
    profile.lookat(at);
    view->camera()->createProjection();
    view->camera()->createView();
    return true;
}

};  // namespace v3d::editor::view::figure
