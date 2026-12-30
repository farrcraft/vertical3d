/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Length.h"

#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>

#include <string>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure::bone {

/**
 **/
boost::shared_ptr<scene::item::Bone> Length::boneOf(const boost::shared_ptr<scene::item::Item>& item) {
    if (const boost::shared_ptr<scene::item::flat::Joint> flat = scene::item::as<scene::item::flat::Joint>(item)) {
        return flat;
    }
    return scene::item::as<scene::item::Joint>(item);
}

/**
 **/
Length::Length(const Bones& bones, float length) :
    length_(length) {
    for (const boost::shared_ptr<scene::item::Bone>& bone : bones) {
        if (bone->length() != length) {
            held_.push_back({ .bone = bone, .before = bone->length() });
        }
    }
}

/**
 **/
void Length::undo() {
    for (const Held& each : held_) {
        each.bone->length(each.before);
    }
}

/**
 **/
void Length::redo() {
    for (const Held& each : held_) {
        each.bone->length(length_);
    }
}

/**
 **/
std::string Length::name() const {
    return "length";
}

/**
 **/
bool Length::empty() const noexcept {
    return held_.empty();
}

};  // namespace v3d::editor::command::figure::bone
