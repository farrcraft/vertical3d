/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placements.h"

#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include "Turned.h"

#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::exchange::drawn {

/**
 **/
std::optional<Placements> Placements::of(const std::vector<glm::mat3>& joint, const std::vector<std::vector<glm::vec2>>& places, float tolerance) {
    std::vector<Turned> turned;
    std::size_t largest = 0;
    float area = 0.0F;
    for (std::size_t frame = 0; frame < joint.size(); frame++) {
        turned.push_back(Turned::of(joint[frame], turned.empty() ? nullptr : &turned.back()));
        const float each = std::abs(turned.back().scale.x * turned.back().scale.y);
        if (each > area) {
            area = each;
            largest = frame;
        }
    }
    if (area <= 0.0F) {
        return std::nullopt;
    }
    Placements made;
    const glm::mat3 inward = glm::inverse(turned[largest].matrix());
    for (const glm::vec2& place : places[largest]) {
        made.points.emplace_back(inward * glm::vec3(place, 1.0F));
    }
    for (std::size_t frame = 0; frame < joint.size(); frame++) {
        const Turned& each = turned[frame];
        const glm::mat3 matrix = each.matrix();
        for (std::size_t point = 0; point < made.points.size(); point++) {
            if (glm::distance(glm::vec2(matrix * glm::vec3(made.points[point], 1.0F)), places[frame][point]) > tolerance) {
                return std::nullopt;
            }
        }
        made.each.push_back({ .position = glm::vec3(each.position, 0.0F), .rotation = glm::angleAxis(each.angle, glm::vec3(0.0F, 0.0F, 1.0F)),
            .scale = glm::vec3(each.scale, 1.0F) });
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange::drawn
