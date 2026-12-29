/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Turning.h"

#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Placement.h>

#include <cmath>

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::chain {

namespace {

/**
 * The smallest turn that takes one direction to another, each with a length of 1.
 **/
glm::quat swing(const glm::vec3& from, const glm::vec3& to) {
    const float cosine = glm::dot(from, to);
    constexpr float OPPOSITE = -1.0F + 1e-6F;
    if (cosine < OPPOSITE) {
        // half a turn about any axis square to the direction
        const glm::vec3 beside = std::abs(from.x) < 0.5F ? glm::vec3(1.0F, 0.0F, 0.0F) : glm::vec3(0.0F, 1.0F, 0.0F);
        const glm::vec3 axis = glm::normalize(glm::cross(from, beside));
        return { 0.0F, axis.x, axis.y, axis.z };
    }
    const glm::vec3 axis = glm::cross(from, to);
    return glm::normalize(glm::quat(1.0F + cosine, axis.x, axis.y, axis.z));
}

};  // namespace

/**
 **/
Turning::Turning(const scene::evaluation::Placed& placed, const glm::vec3& along) :
    space(placed.flat ? placed.flat->space : glm::mat4(1.0F)),
    matrix(placed.flat ? scene::item::flat::inSpace(placed.flat->joint) : placed.world),
    axis(glm::mat3(matrix) * along) {
}

/**
 **/
glm::vec3 Turning::toward(const glm::vec3& place) const {
    return glm::vec3(glm::inverse(space) * glm::vec4(place, 1.0F)) - glm::vec3(matrix[3]);
}

/**
 **/
glm::mat4 Turning::turned(const glm::vec3& way) const {
    const glm::mat3 linear = glm::mat3_cast(swing(glm::normalize(axis), glm::normalize(way))) * glm::mat3(matrix);
    return space * glm::mat4(glm::vec4(linear[0], 0.0F), glm::vec4(linear[1], 0.0F), glm::vec4(linear[2], 0.0F), matrix[3]);
}

};  // namespace v3d::editor::command::chain
