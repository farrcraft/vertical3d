/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parent.h"

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/Figures.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/RigNames.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <optional>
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
    if (!scene::cutOff(*scene_, item_, after_).empty()) {
        return;
    }
    empty_ = false;
    placedBefore_ = standOf(*item_);
    const scene::evaluation::Evaluation evaluation = scene_->evaluate();
    const std::optional<scene::evaluation::Placed> above = after_ ? std::optional(evaluation.placed(after_->id())) : std::nullopt;
    placedAfter_ = movedUnder(*item_, evaluation.pose(*item_), evaluation.placed(item_->id()).world, above ? &*above : nullptr);
    if (item_->kind() == scene::item::Item::Kind::Joint2D && scene::figureWith(*scene_, after_)) {
        names_ = scene::settle({ .joining = scene::flatJoints(*scene_, item_), .there = scene::figureOf(*scene_, after_) });
    }
}

/**
 **/
void Parent::redo() {
    if (empty_) {
        return;
    }
    scene_->parent(item_->id(), after_ ? after_->id() : 0);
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
    scene_->parent(item_->id(), before_ ? before_->id() : 0);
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

};  // namespace v3d::editor::command
