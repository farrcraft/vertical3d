/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/store/internal/Loaded.h>

#include <expected>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::internal {

/**
 * The geometries an item names: a mesh's own, or that of each attachment of a figure that has one,
 * in their order. One it names twice is there twice.
 **/
std::vector<boost::shared_ptr<v3d::brep::BRep>> geometriesOf(const scene::item::Item& item);

/**
 * Check that an item names every geometry the document holds, once its figures have their
 * attachments.
 **/
std::expected<void, v3d::type::Failure> referred(const Loaded& loaded);

};  // namespace v3d::editor::store::internal
