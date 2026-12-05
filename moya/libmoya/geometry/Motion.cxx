/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/Motion.h>

#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/scene/Samples.h>

#include <cstddef>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::moya::geometry {

namespace {

/** A column this short has no direction of its own. **/
constexpr double kShort = 1.0e-15;

/** A unit vector at right angles to a unit one: its cross product with the axis least along it. **/
glm::dvec3 across(const glm::dvec3 & unit) {
    const glm::dvec3 magnitude = glm::abs(unit);
    glm::dvec3 axis { 0.0, 0.0, 1.0 };
    if (magnitude.x <= magnitude.y && magnitude.x <= magnitude.z) {
        axis = glm::dvec3 { 1.0, 0.0, 0.0 };
    } else if (magnitude.y <= magnitude.z) {
        axis = glm::dvec3 { 0.0, 1.0, 0.0 };
    }
    return glm::normalize(glm::cross(unit, axis));
}

};  // namespace

kernel::geometry::Key decompose(const glm::mat4 & transform, float time) {
    kernel::geometry::Key out;
    out.time = time;
    out.translation = glm::vec3(transform[3]);
    const glm::dmat3 linear { glm::mat3(transform) };
    // Gram-Schmidt on the columns. The first column sets the rotation's first axis, and the part
    // of the second at right angles to it sets the second axis. The third axis completes a
    // rotation, so a mirror is left to the scale.
    glm::dmat3 rotation { 1.0 };
    const double first = glm::length(linear[0]);
    rotation[0] = first > kShort ? linear[0] / first : glm::dvec3 { 1.0, 0.0, 0.0 };
    const glm::dvec3 second = linear[1] - (rotation[0] * glm::dot(rotation[0], linear[1]));
    const double along = glm::length(second);
    rotation[1] = along > kShort ? second / along : across(rotation[0]);
    rotation[2] = glm::cross(rotation[0], rotation[1]);
    glm::dmat3 scale = glm::transpose(rotation) * linear;
    // below the diagonal is zero but for rounding
    scale[0][1] = 0.0;
    scale[0][2] = 0.0;
    scale[1][2] = 0.0;
    out.rotation = glm::normalize(glm::quat(glm::mat3(rotation)));
    out.scale = glm::mat3(scale);
    return out;
}

std::vector<kernel::geometry::Key> keys(const scene::Samples & samples) {
    std::vector<kernel::geometry::Key> out;
    out.reserve(samples.values.size());
    for (std::size_t i = 0; i < samples.values.size(); ++i) {
        const float time = i < samples.times.size() ? samples.times[i] : 0.0F;
        kernel::geometry::Key key = decompose(samples.values[i].matrixAt(0), time);
        if (!out.empty() && glm::dot(out.back().rotation, key.rotation) < 0.0F) {
            key.rotation = -key.rotation;
        }
        out.push_back(key);
    }
    return out;
}

};  // namespace v3d::moya::geometry
