/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene {

/**
 **/
boost::shared_ptr<item::flat::Figure> figureWith(const Scene& scene, const boost::shared_ptr<item::Item>& item) {
    boost::shared_ptr<item::Item> at = item;
    while (at && at->kind() == item::Item::Kind::Joint2D) {
        at = scene.parent(at->id());
    }
    return item::as<item::flat::Figure>(at);
}

/**
 **/
std::vector<std::string> cutOff(const Scene& scene, const boost::shared_ptr<item::Item>& item, const boost::shared_ptr<item::Item>& parent) {
    std::vector<std::string> names;
    if (!item || item->kind() != item::Item::Kind::Joint2D) {
        return names;
    }
    const boost::shared_ptr<item::flat::Figure> figure = figureWith(scene, item);
    if (!figure || figureWith(scene, parent) == figure) {
        return names;
    }
    std::set<std::int64_t> moving;
    for (const boost::shared_ptr<item::flat::Joint>& joint : flatJoints(scene, item)) {
        moving.insert(joint->documentId());
    }
    for (const item::flat::Slot& slot : figure->setup().slots) {
        if (moving.contains(slot.joint)) {
            names.push_back(slot.name);
        }
    }
    return names;
}

};  // namespace v3d::editor::scene
