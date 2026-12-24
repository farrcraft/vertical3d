/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Records.h"

#include <api/brep/BRep.h>
#include <api/material/Id.h>

#include <cstddef>
#include <cstdint>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::store {

/**
 **/
void Records::geometry(std::int64_t id, const boost::shared_ptr<v3d::brep::BRep>& geometry) {
    geometry_[id] = geometry;
    ids_[geometry.get()] = id;
}

/**
 **/
boost::shared_ptr<v3d::brep::BRep> Records::geometry(std::int64_t id) const {
    const auto found = geometry_.find(id);
    return found == geometry_.end() ? boost::shared_ptr<v3d::brep::BRep>() : found->second;
}

/**
 **/
std::int64_t Records::idOf(const v3d::brep::BRep& geometry) const {
    const auto found = ids_.find(&geometry);
    return found == ids_.end() ? 0 : found->second;
}

/**
 **/
std::size_t Records::geometries() const noexcept {
    return geometry_.size();
}

/**
 **/
void Records::material(const v3d::material::Id& id) {
    materials_.insert(id);
}

/**
 **/
bool Records::holds(const v3d::material::Id& id) const {
    return materials_.contains(id);
}

};  // namespace v3d::editor::store
