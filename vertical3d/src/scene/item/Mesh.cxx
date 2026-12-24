/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mesh.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Slots.h>
#include <api/material/Id.h>
#include <vertical3d/src/scene/deform/Stack.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>

#include "Item.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item {

/**
 **/
Mesh::Mesh(const boost::shared_ptr<v3d::brep::BRep>& geometry) :
    geometry_(geometry ? geometry : boost::make_shared<v3d::brep::BRep>()) {
}

/**
 **/
Item::Kind Mesh::kind() const noexcept {
    return KIND;
}

/**
 **/
const boost::shared_ptr<v3d::brep::BRep>& Mesh::geometry() const noexcept {
    return geometry_;
}

/**
 **/
void Mesh::geometry(const boost::shared_ptr<v3d::brep::BRep>& geometry) {
    released_ += geometry_->changes();
    geometry_ = geometry ? geometry : boost::make_shared<v3d::brep::BRep>();
    changed();
}

/**
 **/
const Mesh::Mapping& Mesh::materials() const noexcept {
    return materials_;
}

/**
 **/
void Mesh::materials(const Mapping& materials) {
    materials_ = materials;
    std::erase_if(materials_, [](const auto& entry) { return entry.second.nil(); });
    changed();
}

/**
 **/
v3d::material::Id Mesh::material(const std::string& slot) const {
    const auto found = materials_.find(slot);
    return found == materials_.end() ? v3d::material::Id() : found->second;
}

/**
 **/
v3d::material::Id Mesh::worn(v3d::brep::Index face) const {
    const std::optional<v3d::brep::Index> slot = v3d::brep::slotOf(*geometry_, face);
    return slot ? material(geometry_->slots()[*slot]) : v3d::material::Id();
}

/**
 **/
const deform::Stack& Mesh::deformers() const noexcept {
    return deformers_;
}

/**
 **/
void Mesh::deformers(const deform::Stack& deformers) {
    deformers_ = deformers;
    changed();
}

/**
 **/
std::uint64_t Mesh::revision() const noexcept {
    return Item::revision() + released_ + geometry_->changes();
}

};  // namespace v3d::editor::scene::item
