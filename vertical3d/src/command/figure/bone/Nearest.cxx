/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Nearest.h"

#include <api/brep/weight/Bones.h>

#include <cstddef>
#include <limits>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::figure::bone {

namespace {

using v3d::brep::weight::Bones;

float distance(const Bones::Segment& bone, const glm::vec2& point) {
    const glm::vec2 from(bone.start);
    const glm::vec2 along = glm::vec2(bone.end) - from;
    const float squared = glm::dot(along, along);
    const float at = squared > 0.0F ? glm::clamp(glm::dot(point - from, along) / squared, 0.0F, 1.0F) : 0.0F;
    return glm::distance(point, from + (along * at));
}

};  // namespace

/**
 **/
Bones::Segment along(float length, const glm::mat3& placed) {
    const glm::vec2 start(placed * glm::vec3(0.0F, 0.0F, 1.0F));
    const glm::vec2 end(placed * glm::vec3(length, 0.0F, 1.0F));
    return { .start = glm::vec3(start, 0.0F), .end = glm::vec3(end, 0.0F) };
}

/**
 **/
std::size_t nearest(const glm::vec2& point, const std::vector<Bones::Segment>& bones) {
    std::size_t found = 0;
    float least = std::numeric_limits<float>::infinity();
    for (std::size_t each = 0; each < bones.size(); each++) {
        if (const float far = distance(bones[each], point); far < least) {
            found = each;
            least = far;
        }
    }
    return found;
}

};  // namespace v3d::editor::command::figure::bone
