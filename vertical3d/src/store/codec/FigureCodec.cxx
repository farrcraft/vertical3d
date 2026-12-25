/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigureCodec.h"

#include <vertical3d/src/scene/item/flat/Figure.h>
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
scene::item::Item::Kind FigureCodec::kind() const noexcept {
    return scene::item::Item::Kind::Figure;
}

/**
 **/
std::string_view FigureCodec::name() const noexcept {
    return "figure";
}

/**
 **/
std::int64_t FigureCodec::version() const noexcept {
    return VERSION;
}

/**
 **/
boost::json::object FigureCodec::payload(const scene::item::Item& /*item*/, const Records& /*records*/) const {
    return boost::json::object();
}

/**
 **/
Decoded FigureCodec::read(std::int64_t /*version*/, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    return exactly(payload, {}).transform([]() -> boost::shared_ptr<scene::item::Item> { return boost::make_shared<scene::item::flat::Figure>(); });
}

};  // namespace v3d::editor::store::codec
