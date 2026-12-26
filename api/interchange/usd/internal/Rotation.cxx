/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// the Euler angle functions are in glm's experimental extensions
#define GLM_ENABLE_EXPERIMENTAL

#include "Rotation.h"

#include <api/interchange/Node.h>
#include <pxr/usd/usdGeom/xformOp.h>

#include <array>
#include <cmath>
#include <limits>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal {

namespace {

/**
 * How close to half a turn back an angle is taken for half a turn, in radians. Rounding puts an
 * angle a few ten-millionths from it.
 **/
constexpr float HALF_TURN_ROUNDING = 1.0e-5F;

/**
 * An angle in the range from half a turn back to half a turn on, with half a turn always
 * positive. The two ends are the same turn, and only rounding decides which end an angle at half
 * a turn comes from.
 **/
float halfTurnPositive(float angle) {
    return angle < HALF_TURN_ROUNDING - glm::pi<float>() ? angle + glm::two_pi<float>() : angle;
}

};  // namespace

pxr::UsdGeomXformOp::Type Rotation::operationOf(Node::Order order) {
    switch (order) {
        case Node::Order::XZY:
            return pxr::UsdGeomXformOp::TypeRotateXZY;
        case Node::Order::YXZ:
            return pxr::UsdGeomXformOp::TypeRotateYXZ;
        case Node::Order::YZX:
            return pxr::UsdGeomXformOp::TypeRotateYZX;
        case Node::Order::ZXY:
            return pxr::UsdGeomXformOp::TypeRotateZXY;
        case Node::Order::ZYX:
            return pxr::UsdGeomXformOp::TypeRotateZYX;
        case Node::Order::XYZ:
            break;
    }
    return pxr::UsdGeomXformOp::TypeRotateXYZ;
}

glm::vec3 Rotation::anglesOf(const glm::quat& rotation, Node::Order order) {
    const glm::mat4 matrix = glm::mat4_cast(rotation);
    float x = 0.0F;
    float y = 0.0F;
    float z = 0.0F;
    switch (order) {
        case Node::Order::XYZ:
            glm::extractEulerAngleZYX(matrix, z, y, x);
            break;
        case Node::Order::XZY:
            glm::extractEulerAngleYZX(matrix, y, z, x);
            break;
        case Node::Order::YXZ:
            glm::extractEulerAngleZXY(matrix, z, x, y);
            break;
        case Node::Order::YZX:
            glm::extractEulerAngleXZY(matrix, x, z, y);
            break;
        case Node::Order::ZXY:
            glm::extractEulerAngleYXZ(matrix, y, x, z);
            break;
        case Node::Order::ZYX:
            glm::extractEulerAngleXYZ(matrix, x, y, z);
            break;
    }
    return { halfTurnPositive(x), halfTurnPositive(y), halfTurnPositive(z) };
}

std::array<glm::length_t, 3> Rotation::axesOf(Node::Order order) {
    switch (order) {
        case Node::Order::XZY:
            return { 0, 2, 1 };
        case Node::Order::YXZ:
            return { 1, 0, 2 };
        case Node::Order::YZX:
            return { 1, 2, 0 };
        case Node::Order::ZXY:
            return { 2, 0, 1 };
        case Node::Order::ZYX:
            return { 2, 1, 0 };
        case Node::Order::XYZ:
            break;
    }
    return { 0, 1, 2 };
}

float Rotation::near(float angle, float to) {
    const float turn = glm::two_pi<float>();
    return angle - (turn * std::round((angle - to) / turn));
}

glm::vec3 Rotation::anglesNear(const glm::quat& rotation, Node::Order order, const glm::vec3& before) {
    const glm::vec3 first = anglesOf(rotation, order);
    const std::array<glm::length_t, 3> axes = axesOf(order);
    glm::vec3 second = first;
    second[axes[0]] += glm::pi<float>();
    second[axes[1]] = glm::pi<float>() - second[axes[1]];
    second[axes[2]] += glm::pi<float>();
    glm::vec3 best = first;
    float closest = std::numeric_limits<float>::max();
    for (glm::vec3 angles : { first, second }) {
        for (glm::length_t axis = 0; axis < 3; axis++) {
            angles[axis] = near(angles[axis], before[axis]);
        }
        const glm::vec3 apart = glm::abs(angles - before);
        const float distance = apart.x + apart.y + apart.z;
        if (distance < closest) {
            closest = distance;
            best = angles;
        }
    }
    return best;
}

};  // namespace v3d::interchange::usd::internal
