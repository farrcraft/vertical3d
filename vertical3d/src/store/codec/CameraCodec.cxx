/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CameraCodec.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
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
scene::item::Item::Kind CameraCodec::kind() const noexcept {
    return scene::item::Item::Kind::Camera;
}

/**
 **/
std::string_view CameraCodec::name() const noexcept {
    return "camera";
}

/**
 **/
std::int64_t CameraCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
boost::json::object CameraCodec::payload(const scene::item::Item& item, const Records& /*records*/) const {
    const scene::item::Camera::Lens& lens = static_cast<const scene::item::Camera&>(item).lens();
    boost::json::object payload;
    payload["projection"] = lens.projection == scene::item::Camera::Projection::Orthographic ? "orthographic" : "perspective";
    writeNumbers(kind(), scene::Pose{ .lens = lens }, &payload);
    return payload;
}

/**
 **/
Decoded CameraCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    std::vector<std::string> keys = numberFields(kind());
    keys.insert(keys.begin(), "projection");
    if (auto fields = exactly(payload, keys); !fields) {
        return std::unexpected(std::move(fields.error()));
    }
    scene::Pose pose;
    scene::item::Camera::Lens& lens = pose.lens;
    const std::string_view projection = word(payload.at("projection"));
    if (projection == "perspective") {
        lens.projection = scene::item::Camera::Projection::Perspective;
    } else if (projection == "orthographic") {
        lens.projection = scene::item::Camera::Projection::Orthographic;
    } else {
        return v3d::type::fail("its projection is neither perspective nor orthographic");
    }
    if (!readNumbers(kind(), payload, &pose)) {
        return v3d::type::fail("a field of its lens is not a finite number");
    }
    if (!lens.valid()) {
        return v3d::type::fail("its lens is out of range");
    }
    boost::shared_ptr<scene::item::Camera> camera = boost::make_shared<scene::item::Camera>();
    camera->lens(lens);
    return camera;
}

};  // namespace v3d::editor::store::codec
