/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/constraint/Mapping.h>

#include <cstdint>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include "Range.h"

namespace v3d::animation::internal {

/**
 * One property of a skeleton's joint, taken from its place: which of the joint's values it is, and
 * along or about which axis.
 **/
class Property final {
 public:
    enum class Value : std::uint8_t {
        Translation,
        Rotation,
        Scale
    };

    explicit Property(constraint::Mapping::Property property);

    Value value() const noexcept;

    glm::length_t axis() const noexcept;

    /**
     * @param place the joint's
     * @param rest the turn an angle is measured from
     * @return the property. An angle is between minus half a circle and half a circle
     **/
    float of(const Pose::Joint& place, const glm::quat& rest) const;

    /**
     * Read the property to be taken onto another range.
     *
     * @param range the numbers it is taken from. An angle is the one nearest its middle
     **/
    float within(const Range& range, const Pose::Joint& place, const glm::quat& rest) const;

 private:
    static constexpr int AXES = 3;  /**< how many properties each value has, in the order of the axes **/

    Value value_;
    glm::length_t axis_;
};

};  // namespace v3d::animation::internal
