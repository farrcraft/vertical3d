/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "CameraCodec.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

#include "Codec.h"
#include "Payload.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::store {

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
boost::json::object CameraCodec::payload(const scene::item::Item& item) const {
    const scene::item::Camera::Lens& lens = static_cast<const scene::item::Camera&>(item).lens();
    boost::json::object payload;
    payload["projection"] = lens.projection == scene::item::Camera::Projection::Orthographic ? "orthographic" : "perspective";
    payload["fov"] = lens.fov;
    payload["extent"] = lens.extent;
    payload["clipping"] = boost::json::array{ lens.clipping.x, lens.clipping.y };
    return payload;
}

/**
 **/
Decoded CameraCodec::read(const boost::json::object& payload, const Blobs& /*blobs*/) const {
    if (auto fields = exactly(payload, { "projection", "fov", "extent", "clipping" }); !fields) {
        return std::unexpected(std::move(fields.error()));
    }
    scene::item::Camera::Lens lens;
    const std::string_view projection = word(payload.at("projection"));
    if (projection == "perspective") {
        lens.projection = scene::item::Camera::Projection::Perspective;
    } else if (projection == "orthographic") {
        lens.projection = scene::item::Camera::Projection::Orthographic;
    } else {
        return v3d::type::fail("its projection is neither perspective nor orthographic");
    }
    float clipping[2] = { 0.0F, 0.0F };
    if (!numbers(payload.at("fov"), 1, &lens.fov) || !numbers(payload.at("extent"), 1, &lens.extent) ||
        !numbers(payload.at("clipping"), 2, clipping)) {
        return v3d::type::fail("a field of its lens is not a finite number");
    }
    lens.clipping = glm::vec2(clipping[0], clipping[1]);
    if (!lens.valid()) {
        return v3d::type::fail("its lens is out of range");
    }
    boost::shared_ptr<scene::item::Camera> camera = boost::make_shared<scene::item::Camera>();
    camera->lens(lens);
    return camera;
}

};  // namespace v3d::editor::store
