/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rotate.h"

#include <api/render/realtime/canvas/Line.h>
#include <api/type/camera/Profile.h>

#include <cmath>

#include "Motion.h"
#include "Screen.h"
#include "Target.h"

#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::manipulator {

/**
 **/
float Rotate::wrap(float angle) {
    const float turn = 2.0F * glm::pi<float>();
    while (angle > glm::pi<float>()) {
        angle -= turn;
    }
    while (angle < -glm::pi<float>()) {
        angle += turn;
    }
    return angle;
}

/**
 **/
Rotate::Rotate() {
}

/**
 **/
float Rotate::ringDistance(const Placement& placement, const glm::vec3& unit,
    const Screen& screen, const glm::vec2& cursor) {
    glm::vec3 first;
    glm::vec3 second;
    perpendiculars(unit, &first, &second);

    glm::vec2 start;
    bool started = false;
    float nearest = -1.0F;
    for (unsigned int step = 0; step <= ringSides; step++) {
        const float angle = 2.0F * glm::pi<float>() * static_cast<float>(step) /
            static_cast<float>(ringSides);
        const glm::vec3 point = placement.origin +
            (first * std::cos(angle) + second * std::sin(angle)) * placement.size;

        glm::vec2 end;
        if (!project(screen, point, &end)) {
            started = false;
            continue;
        }
        if (!started) {
            started = true;
            start = end;
            continue;
        }

        const float distance = distanceToSegment(start, end, cursor);
        start = end;
        if (distance > tolerance) {
            continue;
        }
        if (nearest < 0.0F || distance < nearest) {
            nearest = distance;
        }
    }
    return nearest;
}

/**
 **/
bool Rotate::offers(const Placement& seat, Axis axis) const noexcept {
    return !seat.flat || axis == Axis::Z;
}

/**
 **/
bool Rotate::grab(const Target& target, const Screen& screen,
    const glm::vec2& cursor, Axis* axis) const {
    const Placement seat = placement(target, screen);
    if (!seat.valid) {
        return false;
    }

    glm::vec2 root;
    if (!project(screen, seat.origin, &root)) {
        return false;
    }

    // the centre handle is the disc inside the rings rather than a point, so that a
    // tumble is as easy to start as a constrained turn
    if (offers(seat, Axis::None) && glm::distance(root, cursor) <= tolerance * centreReach) {
        if (axis != nullptr) {
            *axis = Axis::None;
        }
        return true;
    }

    // a ring is not one segment, so it is tested as the run of segments it is drawn as,
    // each with the base class's segment test
    const glm::vec3 forward = basis(screen).forward;

    const Axis axes[3] = { Axis::X, Axis::Y, Axis::Z };
    bool found = false;
    float nearest = 0.0F;
    for (const Axis handle : axes) {
        if (!offers(seat, handle)) {
            continue;
        }
        const glm::vec3 unit = direction(seat, handle);
        if (std::fabs(glm::dot(unit, forward)) < faceOn) {
            continue;
        }
        const float distance = ringDistance(seat, unit, screen, cursor);
        if (distance < 0.0F) {
            continue;
        }
        if (found && distance >= nearest) {
            continue;
        }
        found = true;
        nearest = distance;
        if (axis != nullptr) {
            *axis = handle;
        }
    }
    return found;
}

/**
 **/
void Rotate::draw(const Target& target, const Screen& screen,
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
        glm::vec3 first;
        glm::vec3 second;
        perpendiculars(direction(seat, handle), &first, &second);
        canvas->circle({.centre = seat.origin, .axisU = first, .axisV = second, .radius = seat.size, .sides = ringSides}, colour(handle));
    }

    if (offers(seat, Axis::None)) {
        marker(canvas, seat, seat.origin, seat.size * centreSize, colour(Axis::None));
    }
}

/**
 **/
float Rotate::swept(const Screen& screen, const Placement& placement, Axis axis,
    const glm::vec2& from, const glm::vec2& to) {
    glm::vec2 root;
    if (!project(screen, placement.origin, &root)) {
        return 0.0F;
    }

    const glm::vec2 before = from - root;
    const glm::vec2 after = to - root;
    // a gesture that starts on the origin has no angle about it
    if (glm::length(before) < 1.0F || glm::length(after) < 1.0F) {
        return 0.0F;
    }

    const float angle = wrap(std::atan2(after.y, after.x) - std::atan2(before.y, before.x));

    // the screen's y runs down, so a positive angle is clockwise as seen. In a right-handed view
    // that is a turn the negative way round an axis that points at the viewer, and a view of
    // the other hand mirrors it
    const glm::vec3 forward = basis(screen).forward;
    const bool towards = glm::dot(direction(placement, axis), forward) < 0.0F;
    const bool mirrored = screen.camera->profile().hand() == v3d::type::camera::Profile::Hand::UpCrossDirection;
    return towards != mirrored ? -angle : angle;
}

/**
 **/
bool Rotate::measure(const Placement& seat, const Screen& screen, const glm::vec2& from,
    const glm::vec2& to, Motion* motion) const {
    glm::quat turn(1.0F, 0.0F, 0.0F, 0.0F);
    if (axis() == Axis::None) {
        const Basis axes = basis(screen);
        const glm::vec3& right = axes.right;
        const glm::vec3& up = axes.up;
        // negated, so the face nearest the viewer follows the cursor: a positive turn
        // about the camera's up carries the far side of the object toward the right
        const glm::vec2 delta = to - from;
        turn = glm::angleAxis(-delta.x * tumbleRate, up) * glm::angleAxis(-delta.y * tumbleRate, right);
    } else {
        const glm::vec3 unit = direction(seat, axis());
        const float angle = swept(screen, seat, axis(), from, to);
        if (angle == 0.0F) {
            return false;
        }
        turn = glm::angleAxis(angle, glm::normalize(unit));
    }

    motion->turn = turn;
    return true;
}

};  // namespace v3d::editor::manipulator
