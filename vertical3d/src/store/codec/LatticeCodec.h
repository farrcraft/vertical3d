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
#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::codec {

/**
 * A lattice's payload is its control points. "counts" is three whole numbers, how many points there
 * are along x, y and z, and "interpolation" is "trilinear" or "bspline". "offsets" is how far each
 * point is from its rest, three numbers for each in the order the points are numbered. Counts a
 * lattice cannot have, and offsets that are not one for each point, are refused.
 *
 * The first version is 2, since a payload at version 1 has no rotation order.
 **/
class LatticeCodec final : public Codec {
 public:
    static constexpr std::int64_t VERSION = 2;

    scene::item::Item::Kind kind() const noexcept override;
    std::string_view name() const noexcept override;
    std::int64_t version() const noexcept override;
    boost::json::object payload(const scene::item::Item& item, const Records& records) const override;
    Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const override;
};

};  // namespace v3d::editor::store::codec
