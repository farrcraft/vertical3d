/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Parent.h"

#include <string>
#include <vector>

#include "Kind.h"

namespace v3d::editor::scene::constraint {

/**
 **/
const std::string& Parent::name() const noexcept {
    return name_;
}

/**
 **/
const std::string& Parent::title() const noexcept {
    return title_;
}

/**
 **/
const std::vector<Kind::Setting>& Parent::settings() const noexcept {
    return settings_;
}

};  // namespace v3d::editor::scene::constraint
