/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joints.h"

#include <vertical3d/src/command/chain/Joints.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::skin {

/**
 **/
std::vector<boost::shared_ptr<scene::item::Joint>> followed(const scene::Scene& scene, const scene::deform::Skinning& skinning) {
    std::vector<boost::shared_ptr<scene::item::Joint>> found;
    for (const scene::deform::Skinning::Bind& bind : skinning.binds) {
        const auto item = std::ranges::find_if(scene.items(), [&bind](const auto& each) { return each->documentId() == bind.joint; });
        const boost::shared_ptr<scene::item::Joint> joint = item == scene.items().end() ? nullptr : scene::item::as<scene::item::Joint>(*item);
        if (joint && std::ranges::find(found, joint) == found.end()) {
            found.push_back(joint);
        }
    }
    return found;
}

/**
 **/
std::vector<boost::shared_ptr<scene::item::Joint>> roots(const scene::Scene& scene) {
    std::vector<boost::shared_ptr<scene::item::Joint>> found;
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<scene::item::Joint> joint = scene::item::as<scene::item::Joint>(item);
        const scene::Items above = scene.ancestors(item->id());
        const bool top = std::ranges::none_of(above, [](const auto& each) { return each->kind() == scene::item::Joint::KIND; });
        if (joint && top) {
            found.push_back(joint);
        }
    }
    return found;
}

/**
 **/
std::vector<boost::shared_ptr<scene::item::Joint>> skeleton(const scene::Scene& scene, const boost::shared_ptr<scene::item::Joint>& root) {
    std::vector<boost::shared_ptr<scene::item::Joint>> found;
    for (const boost::shared_ptr<scene::item::Item>& item : chain::branch(scene, root)) {
        found.push_back(scene::item::as<scene::item::Joint>(item));
    }
    return found;
}

};  // namespace v3d::editor::command::skin
