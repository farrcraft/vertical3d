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
 * A joint's payload is its rest pose and its bone. "rest_translation" and "rest_scale" are three
 * numbers each, and "rest_rotation" is a quaternion as x, y, z and w. "length" is a number, and
 * "axis" the name of the axis the bone runs along, such as "x" or "-x". A rest or a length a
 * joint cannot have is refused. The row's own placement is measured from the rest.
 *
 * The first version is 2, since a payload at version 1 has no rotation order.
 **/
class JointCodec final : public Codec {
 public:
    static constexpr std::int64_t VERSION = 2;

    scene::item::Item::Kind kind() const noexcept override;
    std::string_view name() const noexcept override;
    std::int64_t version() const noexcept override;
    boost::json::object payload(const scene::item::Item& item, const Records& records) const override;
    Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const override;
};

};  // namespace v3d::editor::store::codec
