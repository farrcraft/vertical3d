/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Edit.h"

#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>

#include <string>
#include <vector>

#include "Placement.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Edit::Values Edit::of(const scene::item::Item& item) {
    Values made{ .name = item.name(), .pose = scene::pose(item) };
    if (item.kind() == scene::item::Item::Kind::Curve) {
        made.style = static_cast<const scene::item::Curve&>(item).style();
    } else if (item.kind() == scene::item::Item::Kind::Joint2D) {
        made.givenName = static_cast<const scene::item::flat::Joint&>(item).givenName();
    } else if (item.kind() == scene::item::Item::Kind::Joint) {
        made.axis = static_cast<const scene::item::Joint&>(item).axis();
    }
    return made;
}

/**
 **/
void Edit::apply(scene::item::Item* item, const Values& values) {
    item->name(values.name);
    item->placement(values.pose.placement);
    if (!item->constraints().empty()) {
        item->constraints(scene::constraints(*item, values.pose));
    }
    switch (item->kind()) {
        case scene::item::Item::Kind::Camera:
            static_cast<scene::item::Camera*>(item)->lens(values.pose.lens);
            break;
        case scene::item::Item::Kind::Light:
            static_cast<scene::item::Light*>(item)->emission(values.pose.emission);
            break;
        case scene::item::Item::Kind::Curve:
            static_cast<scene::item::Curve*>(item)->style(values.style);
            break;
        case scene::item::Item::Kind::Mesh: {
            scene::item::Mesh* const mesh = static_cast<scene::item::Mesh*>(item);
            if (!values.pose.deformers.empty()) {
                mesh->deformers(scene::deformers(*mesh, values.pose));
            }
            break;
        }
        case scene::item::Item::Kind::Joint2D: {
            auto* const joint = static_cast<scene::item::flat::Joint*>(item);
            if (values.pose.flat) {
                joint->pose(*values.pose.flat);
            }
            joint->givenName(values.givenName);
            break;
        }
        case scene::item::Item::Kind::Lattice:
            if (values.pose.cage) {
                static_cast<scene::item::lattice::Lattice*>(item)->cage(*values.pose.cage);
            }
            break;
        case scene::item::Item::Kind::Joint: {
            auto* const joint = static_cast<scene::item::Joint*>(item);
            if (values.pose.rest) {
                joint->rest(*values.pose.rest);
            }
            joint->axis(values.axis);
            break;
        }
        case scene::item::Item::Kind::Group:
        case scene::item::Item::Kind::Figure:
            break;
    }
}

/**
 **/
bool Edit::same(const Values& first, const Values& second) {
    const scene::item::Camera::Lens& left = first.pose.lens;
    const scene::item::Camera::Lens& right = second.pose.lens;
    const scene::item::Light::Emission& lit = first.pose.emission;
    const scene::item::Light::Emission& other = second.pose.emission;
    const bool rested = first.pose.rest.has_value() == second.pose.rest.has_value() &&
        (!first.pose.rest || v3d::editor::command::same(*first.pose.rest, *second.pose.rest));
    return first.name == second.name && rested && first.axis == second.axis && v3d::editor::command::same(first.pose.placement, second.pose.placement) &&
        left.projection == right.projection && left.fov == right.fov && left.extent == right.extent &&
        left.clipping == right.clipping && lit.type == other.type && lit.colour == other.colour &&
        lit.intensity == other.intensity && lit.cone == other.cone && lit.delta == other.delta &&
        first.pose.deformers == second.pose.deformers && first.pose.flat == second.pose.flat && first.pose.cage == second.pose.cage &&
        first.pose.constraints == second.pose.constraints &&
        first.givenName == second.givenName && first.style == second.style;
}

/**
 **/
Edit::Edit(const boost::shared_ptr<scene::item::Item>& item, const Values& before, const std::string& what) :
    what_(what) {
    if (item) {
        changes_.push_back({ .item = item, .before = before, .after = of(*item) });
    }
}

/**
 **/
Edit::Edit(const std::vector<Change>& changes, const std::string& what) :
    changes_(changes),
    what_(what) {
}

/**
 **/
void Edit::undo() {
    for (const Change& change : changes_) {
        apply(change.item.get(), change.before);
    }
}

/**
 **/
void Edit::redo() {
    for (const Change& change : changes_) {
        apply(change.item.get(), change.after);
    }
}

/**
 **/
std::string Edit::name() const {
    return what_;
}

};  // namespace v3d::editor::command
