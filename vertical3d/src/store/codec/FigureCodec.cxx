/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigureCodec.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Payload.h>
#include <vertical3d/src/store/Records.h>

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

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
boost::json::object FigureCodec::payload(const scene::item::Item& item, const Records& /*records*/) const {
    return { { "lit", static_cast<const scene::item::flat::Figure&>(item).lit() } };
}

/**
 **/
Decoded FigureCodec::read(std::int64_t version, const boost::json::object& payload, const Blobs& /*blobs*/,
    const Records& /*records*/) const {
    // a payload at version 2 is empty
    const bool switched = version > 2;
    if (auto fields = exactly(payload, switched ? std::vector<std::string>{ "lit" } : std::vector<std::string>()); !fields) {
        return std::unexpected(fields.error());
    }
    boost::shared_ptr<scene::item::flat::Figure> figure = boost::make_shared<scene::item::flat::Figure>();
    if (switched) {
        const boost::json::value& lit = payload.at("lit");
        if (!lit.is_bool()) {
            return v3d::type::fail("its light switch is not a boolean");
        }
        figure->lit(lit.as_bool());
    }
    return figure;
}

};  // namespace v3d::editor::store::codec
