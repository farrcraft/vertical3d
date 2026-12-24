/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "JointCodec.h"

#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::store::codec {

/**
 **/
scene::item::Item::Kind JointCodec::kind() const noexcept {
    return scene::item::Item::Kind::Joint;
}

/**
 **/
std::string_view JointCodec::name() const noexcept {
    return "joint";
}

/**
 **/
std::int64_t JointCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
boost::json::object JointCodec::payload(const scene::item::Item& item, const Records& /*records*/) const {
    const auto& joint = static_cast<const scene::item::Joint&>(item);
    const v3d::type::Transform& rest = joint.rest();
    boost::json::object payload;
    payload["rest_translation"] = vector(rest.position);
    payload["rest_rotation"] = boost::json::array{ rest.rotation.x, rest.rotation.y, rest.rotation.z, rest.rotation.w };
    payload["rest_scale"] = vector(rest.scale);
    payload["length"] = joint.length();
    payload["axis"] = std::string(scene::item::name(joint.axis()));
    return payload;
}

/**
 **/
Decoded JointCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    if (auto fields = exactly(payload, { "rest_translation", "rest_rotation", "rest_scale", "length", "axis" }); !fields) {
        return std::unexpected(std::move(fields.error()));
    }
    std::array<float, 3> translation{};
    std::array<float, 4> rotation{};
    std::array<float, 3> scale{};
    float length = 0.0F;
    if (!numbers(payload.at("rest_translation"), translation.size(), translation.data()) ||
        !numbers(payload.at("rest_rotation"), rotation.size(), rotation.data()) ||
        !numbers(payload.at("rest_scale"), scale.size(), scale.data())) {
        return v3d::type::fail("a field of its rest is not the finite numbers it should be");
    }
    const v3d::type::Transform rest{ .position = glm::vec3(translation[0], translation[1], translation[2]),
        .rotation = glm::quat(rotation[3], rotation[0], rotation[1], rotation[2]), .scale = glm::vec3(scale[0], scale[1], scale[2]) };
    if (!scene::item::Bone::valid(rest)) {
        return v3d::type::fail("its rest has no rotation, or a scale of zero");
    }
    if (!numbers(payload.at("length"), 1, &length) || !scene::item::Bone::valid(length)) {
        return v3d::type::fail("its length is not a number of zero or more");
    }
    const std::optional<scene::item::Joint::Axis> axis = scene::item::axisNamed(word(payload.at("axis")));
    if (!axis) {
        return v3d::type::fail("its axis is not one of the six");
    }
    boost::shared_ptr<scene::item::Joint> joint = boost::make_shared<scene::item::Joint>();
    joint->rest(rest);
    joint->length(length);
    joint->axis(*axis);
    return joint;
}

};  // namespace v3d::editor::store::codec
