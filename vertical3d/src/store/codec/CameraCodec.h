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
 * A camera's payload is its lens: its projection, its angle of view, its orthographic extent and
 * its two clipping distances. A lens a read finds out of range is refused.
 **/
class CameraCodec final : public Codec {
 public:
    static constexpr std::int64_t VERSION = 2;

    scene::item::Item::Kind kind() const noexcept override;
    std::string_view name() const noexcept override;
    std::int64_t version() const noexcept override;
    boost::json::object payload(const scene::item::Item& item, const Records& records) const override;
    Decoded read(std::int64_t version, const boost::json::object& payload, const Blobs& blobs, const Records& records) const override;
};

};  // namespace v3d::editor::store::codec
