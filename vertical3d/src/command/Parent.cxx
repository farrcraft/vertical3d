/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parent.h"

#include <vertical3d/src/command/figure/Held.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Slots.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <string>

#include "Placement.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Parent::Parent(const boost::shared_ptr<scene::Scene>& scene, const Move& move) :
    scene_(scene),
    item_(move.item),
    after_(move.parent) {
    if (!scene_ || !item_ || scene_->item(item_->id()) != item_) {
        return;
    }
    if (after_ && scene_->item(after_->id()) != after_) {
        return;
    }
    before_ = scene_->parent(item_->id());
    if (before_ == after_) {
        return;
    }
    if (after_) {
        const scene::Items above = scene_->ancestors(after_->id());
        if (after_ == item_ || std::ranges::find(above, item_) != above.end()) {
            return;
        }
    }
    if (const auto allowed = scene_->parentable(item_->id(), after_ ? after_->id() : 0); !allowed) {
        refused_ = allowed.error().reason;
        return;
    }
    if (!scene::cutOff(*scene_, item_, after_).empty() && !carry()) {
        return;
    }
    empty_ = false;
    placedBefore_ = standOf(*item_);
    const scene::evaluation::Evaluation evaluation = scene_->evaluate();
    const std::optional<scene::evaluation::Placed> above = after_ ? std::optional(evaluation.placed(after_->id())) : std::nullopt;
    const scene::Pose pose = evaluation.pose(*item_);
    placedAfter_ = movedUnder(*item_, pose, heldAt(pose, evaluation.placed(item_->id())), above ? &*above : nullptr);
    if (item_->kind() == scene::item::Item::Kind::Joint2D && scene::figureWith(*scene_, after_)) {
        names_ = scene::settle({ .joining = scene::flatJoints(*scene_, item_), .there = scene::figureOf(*scene_, after_) });
    }
}

/**
 **/
bool Parent::carry() {
    const boost::shared_ptr<scene::item::flat::Figure> from = scene::figureWith(*scene_, item_);
    const boost::shared_ptr<scene::item::flat::Figure> to = scene::figureWith(*scene_, after_);
    if (!to) {
        return false;
    }
    std::set<std::int64_t> moving;
    for (const boost::shared_ptr<scene::item::flat::Joint>& joint : scene::flatJoints(*scene_, item_)) {
        moving.insert(joint->documentId());
    }
    refused_ = scene::parted(from->setup(), moving);
    if (!refused_.empty()) {
        return false;
    }
    figure::Held left{ .figure = from, .before = from->setup(), .after = from->setup() };
    left.after.withoutJoints(moving);
    figure::Held taken{ .figure = to, .before = to->setup(), .after = to->setup() };
    const scene::item::flat::Setup slots = scene::slotsOn(left.before, [&moving](std::int64_t joint) { return moving.contains(joint); });
    if (const auto joined = scene::join(&taken.after, slots, taken.after.slots.size()); !joined) {
        refused_ = joined.error().reason;
        return false;
    }
    figures_ = { left, taken };
    return true;
}

/**
 **/
void Parent::redo() {
    if (empty_) {
        return;
    }
    // the slots are in neither figure while the joint moves, since it stands in one at a time
    if (!figures_.empty()) {
        figure::give(scene_.get(), *figures_.front().figure, figures_.front().after);
    }
    scene_->parent(item_->id(), after_ ? after_->id() : 0);
    if (!figures_.empty()) {
        figure::give(scene_.get(), *figures_.back().figure, figures_.back().after);
    }
    stand(item_.get(), placedAfter_);
    for (const scene::RigName& name : names_) {
        name.joint->givenName(name.after);
    }
}

/**
 **/
void Parent::undo() {
    if (empty_) {
        return;
    }
    if (!figures_.empty()) {
        figure::give(scene_.get(), *figures_.back().figure, figures_.back().before);
    }
    scene_->parent(item_->id(), before_ ? before_->id() : 0);
    if (!figures_.empty()) {
        figure::give(scene_.get(), *figures_.front().figure, figures_.front().before);
    }
    stand(item_.get(), placedBefore_);
    for (const scene::RigName& name : names_) {
        name.joint->givenName(name.before);
    }
}

/**
 **/
std::string Parent::name() const {
    return "parent";
}

/**
 **/
bool Parent::empty() const noexcept {
    return empty_;
}

/**
 **/
const std::string& Parent::refused() const noexcept {
    return refused_;
}

};  // namespace v3d::editor::command
