/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RigNames.h"

#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <unordered_set>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene {

/**
 **/
FlatJoints flatJoints(const Scene& scene, const boost::shared_ptr<item::Item>& item) {
    FlatJoints found;
    const auto take = [&scene, &found](unsigned int above) {
        for (const boost::shared_ptr<item::Item>& child : scene.children(above)) {
            if (const boost::shared_ptr<item::flat::Joint> joint = item::as<item::flat::Joint>(child)) {
                found.push_back(joint);
            }
        }
    };
    if (const boost::shared_ptr<item::flat::Joint> joint = item::as<item::flat::Joint>(item)) {
        found.push_back(joint);
    } else {
        take(item ? item->id() : 0);
    }
    for (std::size_t index = 0; index < found.size(); index++) {
        take(found[index]->id());
    }
    return found;
}

/**
 **/
FlatJoints figureOf(const Scene& scene, const boost::shared_ptr<item::Item>& item) {
    boost::shared_ptr<item::Item> space = item;
    while (space && space->kind() == item::Item::Kind::Joint2D) {
        space = scene.parent(space->id());
    }
    return flatJoints(scene, space);
}

/**
 **/
std::vector<RigName> settle(const RigName::Meeting& meeting) {
    std::unordered_set<std::string> taken;
    for (const boost::shared_ptr<item::flat::Joint>& joint : meeting.there) {
        if (std::ranges::find(meeting.joining, joint) == meeting.joining.end()) {
            taken.insert(joint->rigName());
        }
    }
    // a name made up here is none of those the joints still to go in have
    std::unordered_set<std::string> used = taken;
    for (const boost::shared_ptr<item::flat::Joint>& joint : meeting.joining) {
        used.insert(joint->rigName());
    }
    std::vector<RigName> made;
    for (const boost::shared_ptr<item::flat::Joint>& joint : meeting.joining) {
        if (taken.insert(joint->rigName()).second) {
            continue;
        }
        const std::string name = Scene::unused(joint->rigName(), used);
        used.insert(name);
        taken.insert(name);
        made.push_back({ .joint = joint, .before = joint->givenName(), .after = name });
    }
    return made;
}

/**
 **/
std::vector<RigName> settle(const Scene& scene) {
    std::vector<RigName> made = settle({ .joining = flatJoints(scene, nullptr) });
    for (const boost::shared_ptr<item::Item>& item : scene.items()) {
        if (item->kind() != item::Item::Kind::Joint2D) {
            const std::vector<RigName> names = settle({ .joining = flatJoints(scene, item) });
            made.insert(made.end(), names.begin(), names.end());
        }
    }
    return made;
}

};  // namespace v3d::editor::scene
