/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Joint.h"

#include <vertical3d/src/scene/item/Item.h>

#include <string>

#include "Pose.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::flat {

/**
 **/
Joint::Joint() {
}

/**
 **/
Item::Kind Joint::kind() const noexcept {
    return KIND;
}

/**
 **/
glm::vec3 Joint::tip() const noexcept {
    return { length(), 0.0F, 0.0F };
}

/**
 **/
const Pose& Joint::pose() const noexcept {
    return pose_;
}

/**
 **/
void Joint::pose(const Pose& pose) noexcept {
    pose_ = pose;
    changed();
}

/**
 **/
const std::string& Joint::rigName() const noexcept {
    return givenName_.empty() ? name() : givenName_;
}

/**
 **/
const std::string& Joint::givenName() const noexcept {
    return givenName_;
}

/**
 **/
void Joint::givenName(const std::string& name) {
    givenName_ = name;
    changed();
}

};  // namespace v3d::editor::scene::item::flat
