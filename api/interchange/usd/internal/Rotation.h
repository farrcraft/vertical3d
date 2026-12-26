/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Node.h>
#include <pxr/usd/usdGeom/xformOp.h>

#include <array>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal {

/**
 * A node's rotation as a rotate operation of its order and the angles it takes.
 **/
class Rotation {
 public:
    /**
     * The rotate operation that turns in an order.
     **/
    static pxr::UsdGeomXformOp::Type operationOf(Node::Order order);
    /**
     * The angles about x, y and z, in radians, that turn as a quaternion does in an order.
     *
     * An order turns about its first axis first, so its matrix is the last axis's rotation times
     * the middle one's times the first one's. glm names its functions by the matrices they
     * multiply, which is the order reversed.
     *
     * Half a turn is given as pi, never as -pi, so the angles do not depend on how a processor
     * rounds.
     **/
    static glm::vec3 anglesOf(const glm::quat& rotation, Node::Order order);
    /**
     * The angles that turn as a rotation does in an order and lie closest to the angles
     * before, so samples a frame apart turn the short way. Three angles have a second set that
     * turns the same: the first and last axes half a turn more, and the middle one half a turn
     * less its own angle. Each set is moved by whole turns toward the angles before, and the
     * closer kept.
     **/
    static glm::vec3 anglesNear(const glm::quat& rotation, Node::Order order, const glm::vec3& before);

 private:
    /**
     * The index of an order's first, middle and last axis.
     **/
    static std::array<glm::length_t, 3> axesOf(Node::Order order);
    /**
     * An angle moved by whole turns to lie within half a turn of another.
     **/
    static float near(float angle, float to);
};

};  // namespace v3d::interchange::usd::internal
