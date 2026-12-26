/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Geometries.h"

#include <api/brep/BRep.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/store/internal/Loaded.h>

#include <expected>
#include <set>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::store::internal {

/**
 **/
std::vector<boost::shared_ptr<v3d::brep::BRep>> geometriesOf(const scene::item::Item& item) {
    std::vector<boost::shared_ptr<v3d::brep::BRep>> found;
    if (item.kind() == scene::item::Item::Kind::Mesh) {
        found.push_back(static_cast<const scene::item::Mesh&>(item).geometry());
    } else if (item.kind() == scene::item::Item::Kind::Figure) {
        for (const scene::item::flat::Attachment& attachment : static_cast<const scene::item::flat::Figure&>(item).setup().attachments) {
            if (const auto* const mesh = std::get_if<scene::item::flat::Mesh>(&attachment.shape)) {
                found.push_back(mesh->geometry);
            }
        }
    }
    return found;
}

/**
 **/
std::expected<void, v3d::type::Failure> referred(const Loaded& loaded) {
    std::set<const v3d::brep::BRep*> shown;
    for (const boost::shared_ptr<scene::item::Item>& item : loaded.items) {
        for (const boost::shared_ptr<v3d::brep::BRep>& geometry : geometriesOf(*item)) {
            // a mesh item of an early version holds geometry that is not a record
            if (loaded.records.idOf(*geometry) != 0) {
                shown.insert(geometry.get());
            }
        }
    }
    if (shown.size() != loaded.records.geometries()) {
        return v3d::type::fail("it holds geometry no mesh refers to");
    }
    return {};
}

};  // namespace v3d::editor::store::internal
