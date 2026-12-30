/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

#include <api/render/realtime/canvas/Line.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::bone {

namespace {

/**
 * How many segments each ring of a joint's ball is drawn with.
 **/
constexpr unsigned int RING_SIDES = 16;

/**
 * The directions of a joint's own axes in the world. A joint scaled to nothing on an axis has no
 * direction there, and takes the world's axes.
 **/
glm::mat3 axesOf(const glm::mat4& world) {
    const glm::quat turn = scene::evaluation::orientation(world);
    return std::isfinite(glm::dot(turn, turn)) ? glm::mat3_cast(turn) : glm::mat3(1.0F);
}

/**
 * One bone, from a joint to its end.
 * @param axes the joint's axes, which the bone's four sides are turned with
 **/
void drawBone(const glm::vec3& from, const glm::vec3& to, const glm::mat3& axes, const glm::vec4& colour, v3d::render::realtime::canvas::Line* canvas) {
    const float length = glm::distance(from, to);
    if (!(length > 0.0F)) {
        return;
    }
    const glm::vec3 along = (to - from) / length;
    // the axis least in line with the bone, which is never close to parallel with it
    glm::length_t least = 0;
    for (glm::length_t axis = 1; axis < 3; axis++) {
        if (std::abs(glm::dot(axes[axis], along)) < std::abs(glm::dot(axes[least], along))) {
            least = axis;
        }
    }
    const float reach = length * Figure::WAIST;
    const glm::vec3 side = glm::normalize(glm::cross(along, axes[least])) * reach;
    const glm::vec3 up = glm::cross(along, side);
    const glm::vec3 middle = from + (along * reach);
    const std::array<glm::vec3, 4> waist = { middle + side, middle + up, middle - side, middle - up };
    for (std::size_t corner = 0; corner < waist.size(); corner++) {
        canvas->line(from, waist[corner], colour);
        canvas->line(waist[corner], waist[(corner + 1) % waist.size()], colour);
        canvas->line(waist[corner], to, colour);
    }
}

};  // namespace

/**
 **/
void draw(const Figure& figure, const glm::vec4& colour, v3d::render::realtime::canvas::Line* canvas) {
    if (canvas == nullptr) {
        return;
    }
    const glm::vec3 joint(figure.world[3]);
    const glm::mat3 axes = axesOf(figure.world);
    float longest = 0.0F;
    for (const glm::vec3& end : figure.ends) {
        longest = std::max(longest, glm::distance(joint, end));
        drawBone(joint, end, axes, colour, canvas);
    }
    const float radius = (longest > 0.0F ? longest : 1.0F) * Figure::BALL;
    for (glm::length_t axis = 0; axis < 3; axis++) {
        canvas->circle({ .centre = joint, .axisU = axes[axis], .axisV = axes[(axis + 1) % 3], .radius = radius, .sides = RING_SIDES }, colour);
    }
}

};  // namespace v3d::editor::view::bone
