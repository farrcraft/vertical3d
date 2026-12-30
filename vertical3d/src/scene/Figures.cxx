/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Skin.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat3x3.hpp>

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
bool CutOff::empty() const noexcept {
    return slots.empty() && skins.empty();
}

/**
 **/
CutOff cutOff(const Scene& scene, const boost::shared_ptr<item::Item>& item, const boost::shared_ptr<item::Item>& parent) {
    CutOff names;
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
    const item::flat::Setup& setup = figure->setup();
    for (const item::flat::Slot& slot : setup.slots) {
        const auto bound = [&slot, &moving](const item::flat::Attachment& each) {
            return each.slot == slot.id && std::ranges::any_of(each.joints(), [&moving](std::int64_t joint) { return moving.contains(joint); });
        };
        if (moving.contains(slot.joint) || std::ranges::any_of(setup.attachments, bound)) {
            names.slots.push_back(slot.name);
        }
    }
    for (const item::flat::Skin& skin : setup.skins) {
        const bool owns = std::ranges::any_of(skin.joints, [&moving](std::int64_t joint) { return moving.contains(joint); });
        if (owns) {
            names.skins.push_back(skin.name);
        }
    }
    return names;
}

/**
 **/
glm::mat3 standsAt(const Scene& scene, std::int64_t joint) {
    const auto found = std::ranges::find(scene.items(), joint, [](const boost::shared_ptr<item::Item>& item) { return item->documentId(); });
    if (found == scene.items().end()) {
        return glm::mat3(1.0F);
    }
    return scene.evaluate().placed((*found)->id()).flat.value_or(evaluation::Placed::Flat()).joint;
}

/**
 **/
std::vector<boost::shared_ptr<item::flat::Figure>> figuresOf(const Scene& scene) {
    std::vector<boost::shared_ptr<item::flat::Figure>> found;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        if (const boost::shared_ptr<item::flat::Figure> figure = item::as<item::flat::Figure>(each)) {
            found.push_back(figure);
        }
    }
    return found;
}

};  // namespace v3d::editor::scene
