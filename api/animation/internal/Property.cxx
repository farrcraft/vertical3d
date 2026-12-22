/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Property.h"

#include <api/animation/Pose.h>
#include <api/animation/constraint/Mapping.h>

#include <cmath>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include "Numbers.h"
#include "Range.h"

namespace v3d::animation::internal {

Property::Property(constraint::Mapping::Property property) :
    value_(static_cast<Value>(static_cast<int>(property) / AXES)),
    axis_(static_cast<glm::length_t>(static_cast<int>(property) % AXES)) {
}

Property::Value Property::value() const noexcept {
    return value_;
}

glm::length_t Property::axis() const noexcept {
    return axis_;
}

float Property::of(const Pose::Joint& place, const glm::quat& rest) const {
    switch (value_) {
        case Value::Translation:
            return place.translation[axis_];
        case Value::Rotation: {
            const glm::quat turn = glm::conjugate(rest) * place.rotation;
            return shortest(2.0F * std::atan2(glm::vec3(turn.x, turn.y, turn.z)[axis_], turn.w));
        }
        case Value::Scale:
            return place.scale[axis_];
    }
    return 0.0F;
}

float Property::within(const Range& range, const Pose::Joint& place, const glm::quat& rest) const {
    const float number = of(place, rest);
    return value_ == Value::Rotation ? range.turned(number) : number;
}

};  // namespace v3d::animation::internal
