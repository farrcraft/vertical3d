/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/Records.h>

#include <cstdint>
#include <string_view>

#include "Codec.h"

#include <boost/json.hpp>

namespace v3d::editor::store::codec {

/**
 * A 2D joint's payload is its own numbers, its rest, its bone, and its name in its rig.
 *
 * "translation" and "scale" are two numbers each. "rotation" is one angle and "shear" two, in
 * degrees. "rest_translation", "rest_rotation", "rest_scale" and "rest_shear" are the rest's.
 * "length" is a number. "inherit" is the word for what it takes from its parent, such as "normal".
 * "rig_name" is empty for a joint its rig names as the item is. A rest or a length a 2D joint
 * cannot have is refused. The row's own placement is not read.
 *
 * The first version is 2, since a payload at version 1 has no rotation order.
 **/
class FlatJointCodec final : public Codec {
 public:
    static constexpr std::int64_t VERSION = 2;

    scene::item::Item::Kind kind() const noexcept override;
    std::string_view name() const noexcept override;
    std::int64_t version() const noexcept override;
    boost::json::object payload(const scene::item::Item& item, const Records& records) const override;
    Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const override;
};

};  // namespace v3d::editor::store::codec
