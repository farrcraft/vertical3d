/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LightCodec.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::codec {

/**
 **/
scene::item::Item::Kind LightCodec::kind() const noexcept {
    return scene::item::Item::Kind::Light;
}

/**
 **/
std::string_view LightCodec::name() const noexcept {
    return "light";
}

/**
 **/
std::int64_t LightCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
boost::json::object LightCodec::payload(const scene::item::Item& item, const Records& /*records*/) const {
    const scene::item::Light::Emission& emission = static_cast<const scene::item::Light&>(item).emission();
    boost::json::object payload;
    switch (emission.type) {
        case scene::item::Light::Type::Point:
            payload["type"] = "point";
            break;
        case scene::item::Light::Type::Distant:
            payload["type"] = "distant";
            break;
        case scene::item::Light::Type::Spot:
            payload["type"] = "spot";
            break;
    }
    writeNumbers(kind(), scene::Pose{ .emission = emission }, &payload);
    return payload;
}

/**
 **/
Decoded LightCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    std::vector<std::string> keys = numberFields(kind());
    keys.insert(keys.begin(), "type");
    if (auto fields = exactly(payload, keys); !fields) {
        return std::unexpected(std::move(fields.error()));
    }
    scene::Pose pose;
    scene::item::Light::Emission& emission = pose.emission;
    const std::string_view type = word(payload.at("type"));
    if (type == "point") {
        emission.type = scene::item::Light::Type::Point;
    } else if (type == "distant") {
        emission.type = scene::item::Light::Type::Distant;
    } else if (type == "spot") {
        emission.type = scene::item::Light::Type::Spot;
    } else {
        return v3d::type::fail("its type is not point, distant or spot");
    }
    if (!readNumbers(kind(), payload, &pose)) {
        return v3d::type::fail("a field of its emission is not a finite number");
    }
    if (!emission.valid()) {
        return v3d::type::fail("its emission is out of range");
    }
    boost::shared_ptr<scene::item::Light> light = boost::make_shared<scene::item::Light>();
    light->emission(emission);
    return light;
}

};  // namespace v3d::editor::store::codec
