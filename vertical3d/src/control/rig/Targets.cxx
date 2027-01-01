/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Targets.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/command/weight/Target.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/weight/Shown.h>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <variant>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::rig {

/**
 **/
std::string keyOf(const command::weight::Target& target) {
    const std::string item = std::to_string(target.item()->documentId());
    const auto attachment = target.attachment();
    return attachment ? item + " " + std::to_string((*attachment)->id) : item;
}

/**
 **/
std::optional<v3d::brep::Index> chosenOf(const view::weight::Shown& shown, const command::weight::Target& target, const v3d::brep::BRep& geometry) {
    return target.part ? shown.ofFigure(geometry) : shown.of(geometry);
}

/**
 **/
std::map<std::string, std::string> followedBy(const command::weight::Target& target) {
    std::map<std::string, std::string> joints;
    const auto attachment = target.attachment();
    if (!attachment) {
        return joints;
    }
    const scene::Items& items = target.scene->items();
    for (const scene::item::flat::Mesh::Bind& bind : std::get<scene::item::flat::Mesh>((*attachment)->shape).binds) {
        const auto joint = std::ranges::find_if(items, [&bind](const boost::shared_ptr<scene::item::Item>& each) { return each->documentId() == bind.joint; });
        if (joint != items.end()) {
            joints.emplace(bind.group, (*joint)->name());
        }
    }
    return joints;
}

};  // namespace v3d::editor::control::rig
