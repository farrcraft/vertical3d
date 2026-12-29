/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "RigNames.h"

#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Figures.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene {

/**
 **/
FlatJoints flatJoints(const Scene& scene, const boost::shared_ptr<item::Item>& item) {
    // the scene is read once, since Scene::children() reads all of it for each joint
    std::unordered_map<unsigned int, FlatJoints> beneath;
    std::unordered_map<unsigned int, std::size_t> places;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        if (const boost::shared_ptr<item::flat::Joint> joint = item::as<item::flat::Joint>(each)) {
            const boost::shared_ptr<item::Item> above = scene.parent(joint->id());
            beneath[above ? above->id() : 0].push_back(joint);
            places.emplace(joint->id(), places.size());
        }
    }
    // the joints whose parents are taken, by their places in the scene
    std::map<std::size_t, boost::shared_ptr<item::flat::Joint>> ready;
    const auto take = [&](unsigned int above) {
        const auto children = beneath.find(above);
        if (children != beneath.end()) {
            for (const boost::shared_ptr<item::flat::Joint>& each : children->second) {
                ready.emplace(places.at(each->id()), each);
            }
        }
    };
    if (const boost::shared_ptr<item::flat::Joint> joint = item::as<item::flat::Joint>(item)) {
        ready.emplace(0, joint);
    } else {
        take(item ? item->id() : 0);
    }
    FlatJoints found;
    while (!ready.empty()) {
        const boost::shared_ptr<item::flat::Joint> next = ready.begin()->second;
        ready.erase(ready.begin());
        found.push_back(next);
        take(next->id());
    }
    return found;
}

/**
 **/
FlatJoints figureOf(const Scene& scene, const boost::shared_ptr<item::Item>& item) {
    const boost::shared_ptr<item::flat::Figure> figure = figureWith(scene, item);
    return figure ? flatJoints(scene, figure) : FlatJoints();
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
    std::vector<RigName> made;
    for (const boost::shared_ptr<item::Item>& item : scene.items()) {
        if (item->kind() == item::Item::Kind::Figure) {
            const std::vector<RigName> names = settle({ .joining = flatJoints(scene, item) });
            made.insert(made.end(), names.begin(), names.end());
        }
    }
    return made;
}

};  // namespace v3d::editor::scene
