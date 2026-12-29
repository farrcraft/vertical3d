/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Records.h>

#include <cstdint>
#include <string>
#include <string_view>

#include "Codec.h"

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::codec {

/**
 * A figure's payload is "lit", a boolean. Its slots, attachments and skins are rows of their own,
 * which internal::storeFigure() writes and internal::loadFigures() reads.
 *
 * The first version is 2, since a payload at version 1 has no rotation order. A payload at version
 * 2 has no "lit", and reads as a figure that is not lit.
 **/
class FigureCodec final : public Codec {
 public:
    static constexpr std::int64_t VERSION = 3;

    scene::item::Item::Kind kind() const noexcept override;
    std::string_view name() const noexcept override;
    std::int64_t version() const noexcept override;
    boost::json::object payload(const scene::item::Item& item, const Records& records) const override;
    Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const override;
};

};  // namespace v3d::editor::store::codec
