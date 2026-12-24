/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Tangents.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::interchange::gltf::internal {

namespace {

/** A length below this has no direction. **/
constexpr float SHORTEST = 1.0e-12F;

/**
 * The part of a direction that is square to a normal, of length one, or zero when there is none.
 **/
glm::vec3 square(const glm::vec3& direction, const glm::vec3& normal) {
    const glm::vec3 flat = direction - (normal * glm::dot(normal, direction));
    const float length = glm::length(flat);
    return length > SHORTEST ? flat / length : glm::vec3(0.0F);
}

/** The angle a triangle has at a corner. **/
float angleAt(const glm::vec3& corner, const glm::vec3& next, const glm::vec3& last) {
    const glm::vec3 one = next - corner;
    const glm::vec3 other = last - corner;
    const float lengths = glm::length(one) * glm::length(other);
    return lengths > SHORTEST ? std::acos(std::clamp(glm::dot(one, other) / lengths, -1.0F, 1.0F)) : 0.0F;
}

/**
 * The way u runs over a triangle, and in w the side of its UVs, which is zero when they have no
 * area.
 **/
glm::vec4 runOf(const Corner& first, const Corner& second, const Corner& third) {
    const glm::vec2 one = second.uv - first.uv;
    const glm::vec2 other = third.uv - first.uv;
    const float area = (one.x * other.y) - (other.x * one.y);
    if (std::abs(area) <= SHORTEST) {
        return glm::vec4(0.0F);
    }
    const float side = area > 0.0F ? 1.0F : -1.0F;
    return { (((second.point - first.point) * other.y) - ((third.point - first.point) * one.y)) * side, side };
}

/** What two corners have to share to share a tangent, as bytes. **/
std::string keyOf(const Corner& corner, float side) {
    std::string key(reinterpret_cast<const char*>(&corner), sizeof(Corner));
    key.push_back(side < 0.0F ? '-' : '+');
    return key;
}

/** Any direction square to a normal. **/
glm::vec3 anySquare(const glm::vec3& normal) {
    const glm::vec3 other = std::abs(normal.x) < 0.5F ? glm::vec3(1.0F, 0.0F, 0.0F) : glm::vec3(0.0F, 1.0F, 0.0F);
    return square(other, normal);
}

};  // namespace

std::vector<glm::vec4> tangentsOf(const std::vector<Corner>& corners) {
    std::unordered_map<std::string, glm::vec3> sums;
    std::vector<float> sides(corners.size(), 1.0F);
    for (std::size_t first = 0; first + 2 < corners.size(); first += 3) {
        const glm::vec4 run = runOf(corners[first], corners[first + 1], corners[first + 2]);
        if (run.w == 0.0F) {
            continue;
        }
        for (std::size_t at = 0; at < 3; at++) {
            const Corner& corner = corners[first + at];
            const float angle = angleAt(corner.point, corners[first + ((at + 1) % 3)].point, corners[first + ((at + 2) % 3)].point);
            sides[first + at] = run.w;
            sums[keyOf(corner, run.w)] += square(glm::vec3(run), corner.normal) * angle;
        }
    }
    std::vector<glm::vec4> tangents;
    tangents.reserve(corners.size());
    for (std::size_t at = 0; at < corners.size(); at++) {
        const auto found = sums.find(keyOf(corners[at], sides[at]));
        glm::vec3 along = found == sums.end() ? glm::vec3(0.0F) : square(found->second, corners[at].normal);
        if (along == glm::vec3(0.0F)) {
            along = anySquare(corners[at].normal);
        }
        tangents.emplace_back(along, sides[at]);
    }
    return tangents;
}

};  // namespace v3d::interchange::gltf::internal
