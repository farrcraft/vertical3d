/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Transform.h"

#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command {

/**
 **/
Transform::Transform(const std::vector<Change>& changes, const std::string& mode) :
    changes_(changes),
    mode_(mode) {
}

/**
 **/
void Transform::put(bool after) const {
    for (const Change& change : changes_) {
        if (const boost::shared_ptr<scene::item::flat::Joint> joint = scene::item::as<scene::item::flat::Joint>(change.item)) {
            if (change.flat) {
                scene::item::flat::Pose pose = joint->pose();
                pose.own = after ? change.flat->after : change.flat->before;
                joint->pose(pose);
            }
        } else if (change.item) {
            change.item->placement(after ? change.after : change.before);
        }
    }
}

/**
 **/
void Transform::undo() {
    put(false);
}

/**
 **/
void Transform::redo() {
    put(true);
}

/**
 **/
std::string Transform::name() const {
    return mode_;
}

};  // namespace v3d::editor::command
