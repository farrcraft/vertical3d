/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/geometry/Cache.h>

#include <moya/libmoya/geometry/internal/Pieces.h>

#include <cstdint>
#include <memory>

namespace v3d::moya::geometry {

Cache::Cache() : pieces_(std::make_unique<internal::Pieces>()) {
}

Cache::~Cache() = default;

void Cache::forget(std::uint32_t index) {
    pieces_->byIndex.erase(index);
    grids_.erase(index);
    forgotten_.insert(index);
}

};  // namespace v3d::moya::geometry
