/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Aim.h"

#include <string>
#include <vector>

#include "Kind.h"

namespace v3d::editor::scene::constraint {

/**
 **/
const std::string& Aim::name() const noexcept {
    return name_;
}

/**
 **/
const std::string& Aim::title() const noexcept {
    return title_;
}

/**
 **/
const std::vector<Kind::Setting>& Aim::settings() const noexcept {
    return settings_;
}

/**
 **/
bool Aim::single() const noexcept {
    return true;
}

/**
 **/
bool Aim::poled() const noexcept {
    return true;
}

};  // namespace v3d::editor::scene::constraint
