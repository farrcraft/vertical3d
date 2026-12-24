/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FlatJointCodec.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::store::codec {

namespace {

boost::json::array pair(const glm::vec2& value) {
    return boost::json::array{ value.x, value.y };
}

};  // namespace

/**
 **/
scene::item::Item::Kind FlatJointCodec::kind() const noexcept {
    return scene::item::Item::Kind::Joint2D;
}

/**
 **/
std::string_view FlatJointCodec::name() const noexcept {
    return "joint2d";
}

/**
 **/
std::int64_t FlatJointCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
boost::json::object FlatJointCodec::payload(const scene::item::Item& item, const Records& /*records*/) const {
    const auto& joint = static_cast<const scene::item::flat::Joint&>(item);
    const scene::item::flat::Placement& rest = joint.pose().rest;
    boost::json::object payload;
    writeNumbers(kind(), scene::pose(item), &payload);
    payload["rest_translation"] = pair(rest.translation);
    payload["rest_rotation"] = rest.rotation;
    payload["rest_scale"] = pair(rest.scale);
    payload["rest_shear"] = pair(rest.shear);
    payload["length"] = joint.length();
    payload["inherit"] = std::string(scene::item::flat::name(joint.pose().inherit));
    payload["rig_name"] = joint.givenName();
    return payload;
}

/**
 **/
Decoded FlatJointCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    std::vector<std::string> fields = numberFields(kind());
    fields.insert(fields.end(), { "rest_translation", "rest_rotation", "rest_scale", "rest_shear", "length", "inherit", "rig_name" });
    if (auto found = exactly(payload, fields); !found) {
        return std::unexpected(std::move(found.error()));
    }
    scene::Pose pose;
    pose.flat = scene::item::flat::Pose();
    if (!readNumbers(kind(), payload, &pose)) {
        return v3d::type::fail("a number of its placement is not the finite numbers it should be");
    }
    scene::item::flat::Placement& rest = pose.flat->rest;
    if (!numbers(payload.at("rest_translation"), 2, &rest.translation.x) || !numbers(payload.at("rest_rotation"), 1, &rest.rotation) ||
        !numbers(payload.at("rest_scale"), 2, &rest.scale.x) || !numbers(payload.at("rest_shear"), 2, &rest.shear.x)) {
        return v3d::type::fail("a field of its rest is not the finite numbers it should be");
    }
    if (!scene::item::flat::valid(rest)) {
        return v3d::type::fail("its rest has a scale of zero");
    }
    float length = 0.0F;
    if (!numbers(payload.at("length"), 1, &length) || !scene::item::Bone::valid(length)) {
        return v3d::type::fail("its length is not a number of zero or more");
    }
    const std::optional<scene::item::flat::Inherit> inherit = scene::item::flat::inheritNamed(word(payload.at("inherit")));
    if (!inherit) {
        return v3d::type::fail("what it inherits is not one of the five choices");
    }
    pose.flat->inherit = *inherit;
    if (!payload.at("rig_name").is_string()) {
        return v3d::type::fail("its name in its rig is not text");
    }
    boost::shared_ptr<scene::item::flat::Joint> joint = boost::make_shared<scene::item::flat::Joint>();
    joint->pose(*pose.flat);
    joint->length(length);
    joint->givenName(std::string(word(payload.at("rig_name"))));
    return joint;
}

};  // namespace v3d::editor::store::codec
