/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figures.h"

#include <optional>
#include <utility>

#include "Figure.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::bone {

/**
 **/
void Figures::enter(unsigned int id, const glm::mat4& world, const glm::vec3& tip) {
    if (!above_.empty()) {
        above_.back().figure.ends.emplace_back(world[3]);
    }
    above_.push_back({ .id = id, .tip = glm::vec3(world * glm::vec4(tip, 1.0F)), .figure = { .world = world } });
}

/**
 **/
std::optional<Figure> Figures::leave(unsigned int id) {
    if (above_.empty() || above_.back().id != id) {
        return std::nullopt;
    }
    Entered last = std::move(above_.back());
    above_.pop_back();
    if (last.figure.ends.empty()) {
        last.figure.ends.push_back(last.tip);
    }
    return std::move(last.figure);
}

};  // namespace v3d::editor::view::bone
