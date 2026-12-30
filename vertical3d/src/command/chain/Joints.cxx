/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joints.h"

#include <api/type/Failure.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::chain {

/**
 **/
bool isJoint(const boost::shared_ptr<scene::item::Item>& item) {
    return item && (item->kind() == scene::item::Item::Kind::Joint || item->kind() == scene::item::Item::Kind::Joint2D);
}

/**
 **/
std::expected<scene::Items, v3d::type::Failure> jointsOf(const scene::Items& items, const std::string& what) {
    scene::Items found;
    for (const boost::shared_ptr<scene::item::Item>& item : items) {
        if (!isJoint(item)) {
            return v3d::type::fail(what + ": " + (item ? item->name() + " is not a joint" : "there is no item"));
        }
        if (std::ranges::find(found, item) == found.end()) {
            found.push_back(item);
        }
    }
    if (found.empty()) {
        return v3d::type::fail(what + ": joints are selected or given, and none was");
    }
    return found;
}

/**
 **/
scene::Items below(const scene::Scene& scene, const scene::item::Item& joint) {
    scene::Items found;
    scene::Items left = scene.children(joint.id());
    std::ranges::reverse(left);
    while (!left.empty()) {
        const boost::shared_ptr<scene::item::Item> each = left.back();
        left.pop_back();
        if (each->kind() == joint.kind()) {
            found.push_back(each);
            continue;
        }
        const scene::Items beneath = scene.children(each->id());
        left.insert(left.end(), beneath.rbegin(), beneath.rend());
    }
    return found;
}

/**
 **/
scene::Items branch(const scene::Scene& scene, const boost::shared_ptr<scene::item::Item>& top) {
    scene::Items found{ top };
    for (std::size_t each = 0; each < found.size(); each++) {
        const scene::Items beneath = below(scene, *found[each]);
        found.insert(found.end(), beneath.begin(), beneath.end());
    }
    return found;
}

/**
 **/
scene::Items skeletons(const scene::Scene& scene, const scene::Items& joints) {
    scene::Items found;
    for (const boost::shared_ptr<scene::item::Item>& each : joints) {
        boost::shared_ptr<scene::item::Item> top = each;
        for (const boost::shared_ptr<scene::item::Item>& above : scene.ancestors(each->id())) {
            top = above->kind() == each->kind() ? above : top;
        }
        if (std::ranges::find(found, top) == found.end()) {
            const scene::Items whole = branch(scene, top);
            found.insert(found.end(), whole.begin(), whole.end());
        }
    }
    return found;
}

/**
 **/
scene::Items downward(const scene::Scene& scene, const scene::Items& joints) {
    scene::Items made = joints;
    std::ranges::stable_sort(made, {}, [&scene](const boost::shared_ptr<scene::item::Item>& item) { return scene.ancestors(item->id()).size(); });
    return made;
}

/**
 **/
glm::vec3 origin(const scene::evaluation::Evaluation& shown, const scene::item::Item& item) {
    return { shown.placed(item.id()).world[3] };
}

};  // namespace v3d::editor::command::chain
