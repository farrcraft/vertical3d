/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Kind.h"

#include <limits>
#include <string>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::constraint {

/**
 **/
bool Kind::chains() const noexcept {
    return false;
}

/**
 **/
bool Kind::single() const noexcept {
    return false;
}

/**
 **/
bool Kind::poled() const noexcept {
    return false;
}

/**
 **/
Kind::Setting Kind::share(const std::string& name, float initial) {
    return { .name = name, .initial = initial };
}

/**
 **/
Kind::Setting Kind::any(const std::string& name, float initial) {
    return { .name = name, .initial = initial, .minimum = std::numeric_limits<float>::lowest(), .maximum = std::numeric_limits<float>::max() };
}

/**
 **/
glm::vec3 Kind::three(const Numbers& numbers, const std::string& group) {
    return { numbers.at(group + ".x"), numbers.at(group + ".y"), numbers.at(group + ".z") };
}

};  // namespace v3d::editor::scene::constraint
