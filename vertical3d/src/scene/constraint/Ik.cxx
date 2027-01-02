/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Ik.h"

#include <string>
#include <vector>

#include "Kind.h"

namespace v3d::editor::scene::constraint {

/**
 **/
const std::string& Ik::name() const noexcept {
    return name_;
}

/**
 **/
const std::string& Ik::title() const noexcept {
    return title_;
}

/**
 **/
const std::vector<Kind::Setting>& Ik::settings() const noexcept {
    return settings_;
}

/**
 **/
bool Ik::chains() const noexcept {
    return true;
}

/**
 **/
bool Ik::poled() const noexcept {
    return true;
}

};  // namespace v3d::editor::scene::constraint
