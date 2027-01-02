/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Group.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "Placement.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

/**
 **/
Group::Group(const boost::shared_ptr<scene::Scene>& scene, const scene::Items& items) :
    scene_(scene),
    group_(boost::make_shared<scene::item::Group>()) {
    group_->name("Group");
    if (!scene_) {
        return;
    }
    scene::Items gathered;
    for (const boost::shared_ptr<scene::item::Item>& item : scene_->uppermost(items)) {
        if (scene_->item(item->id()) == item) {
            gathered.push_back(item);
        }
    }
    const auto held = [this](const boost::shared_ptr<scene::item::Item>& item) { return !scene::cutOff(*scene_, item, nullptr).empty(); };
    if (gathered.empty() || std::ranges::any_of(gathered, held)) {
        return;
    }

    const boost::shared_ptr<scene::item::Item> first = scene_->parent(gathered.front()->id());
    const bool shared = std::all_of(gathered.begin(), gathered.end(),
        [&](const boost::shared_ptr<scene::item::Item>& item) { return scene_->parent(item->id()) == first; });
    if (shared) {
        parent_ = first;
    }
    // the new group poses nothing, so what may go where it goes may go beneath it
    for (const boost::shared_ptr<scene::item::Item>& item : gathered) {
        if (const auto allowed = scene_->parentable(item->id(), parent_ ? parent_->id() : 0); !allowed) {
            refused_ = allowed.error().reason;
            return;
        }
    }

    // the centre is in the space of the group's parent. An item already beneath that parent
    // gives its translation, and any other item, which then has no parent, its world origin.
    // Both are where the item is shown, which a curve or a constraint may decide, and an undo
    // gives the item back its own placement
    const scene::evaluation::Evaluation evaluation = scene_->evaluate();
    glm::vec3 centre(0.0F);
    std::vector<v3d::type::Transform> own;
    for (const boost::shared_ptr<scene::item::Item>& item : gathered) {
        const Member member{ .item = item, .parent = scene_->parent(item->id()), .before = standOf(*item), .after = {} };
        own.push_back(evaluation.pose(*item).stands());
        centre += member.parent == parent_ ? evaluation.stands(*item).position : glm::vec3(evaluation.placed(item->id()).world[3]);
        members_.push_back(member);
    }
    centre /= static_cast<float>(members_.size());
    const auto isFlat = [](const Member& member) { return member.item->kind() == scene::item::Item::Kind::Joint2D; };
    if (shared && std::ranges::any_of(members_, isFlat)) {
        centre.z = 0.0F;
    }
    group_->translation(centre);

    const std::optional<scene::evaluation::Placed> above = parent_ ? std::optional(evaluation.placed(parent_->id())) : std::nullopt;
    const scene::evaluation::Placed placed = scene::evaluation::under(scene::pose(*group_), above ? &*above : nullptr);
    for (std::size_t index = 0; index < members_.size(); index++) {
        Member& member = members_[index];
        const scene::Pose pose = evaluation.pose(*member.item);
        if (!isFlat(member) && member.parent == parent_) {
            // the group only moves the origin, so the rest of the placement carries over exactly
            own[index].position -= centre;
            member.after = moved(*member.item, pose, own[index]);
        } else {
            // the world matrix less the group's offset, taken apart. Any shear it holds is lost,
            // but for a 2D joint's
            member.after = movedUnder(*member.item, pose, heldAt(pose, evaluation.placed(member.item->id())), &placed);
        }
    }
}

/**
 **/
void Group::redo() {
    if (!scene_ || members_.empty()) {
        return;
    }
    scene_->deselect();
    scene_->add(group_);
    scene_->parent(group_->id(), parent_ ? parent_->id() : 0);
    for (const Member& member : members_) {
        scene_->parent(member.item->id(), group_->id());
        stand(member.item.get(), member.after);
    }
    group_->selected(true);
}

/**
 **/
void Group::undo() {
    if (!scene_ || members_.empty()) {
        return;
    }
    // the items are moved out before the group goes, since removing it would take them too
    for (const Member& member : members_) {
        scene_->parent(member.item->id(), member.parent ? member.parent->id() : 0);
        stand(member.item.get(), member.before);
        member.item->selected(true);
    }
    group_->selected(false);
    scene_->remove(group_->id());
}

/**
 **/
std::string Group::name() const {
    return "group";
}

/**
 **/
const boost::shared_ptr<scene::item::Group>& Group::group() const noexcept {
    return group_;
}

/**
 **/
bool Group::empty() const noexcept {
    return members_.empty();
}

/**
 **/
const std::string& Group::refused() const noexcept {
    return refused_;
}

};  // namespace v3d::editor::command
