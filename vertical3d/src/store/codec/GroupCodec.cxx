/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "GroupCodec.h"

#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::codec {

/**
 **/
scene::item::Item::Kind GroupCodec::kind() const noexcept {
    return scene::item::Item::Kind::Group;
}

/**
 **/
std::string_view GroupCodec::name() const noexcept {
    return "group";
}

/**
 **/
std::int64_t GroupCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
boost::json::object GroupCodec::payload(const scene::item::Item& /*item*/, const Records& /*records*/) const {
    return boost::json::object();
}

/**
 **/
Decoded GroupCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    return exactly(payload, {}).transform([]() -> boost::shared_ptr<scene::item::Item> { return boost::make_shared<scene::item::Group>(); });
}

};  // namespace v3d::editor::store::codec
