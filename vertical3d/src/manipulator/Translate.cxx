/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Translate.h"

#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Camera.h>
#include <api/type/geometry/Plane.h>
#include <api/type/geometry/Ray.h>

#include <cmath>
#include <optional>

#include "Motion.h"
#include "Screen.h"
#include "Target.h"

#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::manipulator {

/**
 **/
Translate::Translate() {
}

/**
 **/
void Translate::draw(const Target& target, const Screen& screen,
    v3d::render::realtime::canvas::Line* canvas) const {
    if (canvas == nullptr) {
        return;
    }
    const Placement seat = placement(target, screen);
    if (!seat.valid) {
        return;
    }

    const Axis axes[3] = { Axis::X, Axis::Y, Axis::Z };
    for (const Axis handle : axes) {
        if (!offers(seat, handle)) {
            continue;
        }
        const glm::vec3 unit = direction(seat, handle);
        const glm::vec3 tip = seat.origin + unit * seat.size;
        const glm::vec4 tint = colour(handle);

        canvas->line(seat.origin, tip, tint);

        // the head is a cone, and a cone drawn in lines is its base ring and a few of
        // its edges
        const glm::vec3 base = tip - unit * (seat.size * headLength);
        const float radius = seat.size * headRadius;
        glm::vec3 first;
        glm::vec3 second;
        perpendiculars(unit, &first, &second);
        canvas->circle({.centre = base, .axisU = first, .axisV = second, .radius = radius, .sides = headSides}, tint);
        for (unsigned int spoke = 0; spoke < headSpokes; spoke++) {
            const float angle = 2.0F * glm::pi<float>() * static_cast<float>(spoke) /
                static_cast<float>(headSpokes);
            const glm::vec3 rim = base + (first * std::cos(angle) + second * std::sin(angle)) * radius;
            canvas->line(rim, tip, tint);
        }
    }

    marker(canvas, seat, seat.origin, seat.size * centreSize, colour(Axis::None));
}

/**
 **/
bool Translate::inPlane(const Placement& seat, const Screen& screen, const glm::vec2& from, const glm::vec2& to, glm::vec3* offset) {
    const glm::vec3 normal = direction(seat, Axis::Z);
    v3d::type::geometry::Plane plane;
    plane.calculate(normal, seat.origin);
    const glm::vec4& region = screen.region;
    const int viewport[4] = { static_cast<int>(region.x), static_cast<int>(region.y), static_cast<int>(region.z), static_cast<int>(region.w) };
    for (const glm::vec2& cursor : { from, to }) {
        if (std::abs(glm::dot(screen.camera->ray(cursor, viewport).direction(), normal)) < faceOn) {
            return false;
        }
    }
    const std::optional<glm::vec3> before = screen.camera->pick(from, viewport, plane);
    const std::optional<glm::vec3> after = screen.camera->pick(to, viewport, plane);
    if (!before || !after) {
        return false;
    }
    *offset = *after - *before;
    return true;
}

/**
 **/
bool Translate::measure(const Placement& seat, const Screen& screen, const glm::vec2& from,
    const glm::vec2& to, Motion* motion) const {
    glm::vec3 offset(0.0F, 0.0F, 0.0F);
    if (axis() == Axis::None && !(seat.flat && inPlane(seat, screen, from, to, &offset))) {
        // the centre handle: both components of the gesture move the object, in the
        // plane of the screen. Screen y points down, so a downward drag runs against
        // the camera's up
        const Basis axes = basis(screen);
        const glm::vec3& right = axes.right;
        const glm::vec3& up = axes.up;
        const float scale = unitsPerPixel(screen, seat.origin);
        const glm::vec2 delta = to - from;
        // a flat target takes the part of this that lies in its plane
        offset = right * (delta.x * scale) - up * (delta.y * scale);
    } else if (axis() != Axis::None) {
        offset = direction(seat, axis()) * along(screen, seat, axis(), from, to);
    }

    // by an offset, not to a position: a drag measures how far the gesture went
    motion->offset = offset;
    return true;
}

};  // namespace v3d::editor::manipulator
