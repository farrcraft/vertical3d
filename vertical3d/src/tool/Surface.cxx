/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Surface.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/type/geometry/Ray.h>

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::tool {

/**
 **/
Surface::Surface(const v3d::brep::BRep& shown, const glm::mat4& world) {
    glm::vec3 low(std::numeric_limits<float>::max());
    glm::vec3 high(std::numeric_limits<float>::lowest());
    std::vector<glm::vec3> points;
    points.reserve(shown.vertexCount());
    for (v3d::brep::Index vertex = 0; vertex < shown.vertexCount(); vertex++) {
        points.emplace_back(world * glm::vec4(shown.vertex(vertex)->point(), 1.0F));
        low = glm::min(low, points.back());
        high = glm::max(high, points.back());
    }
    // a mesh placed as its mirror image has its triangles turned round
    const bool mirrored = glm::determinant(glm::mat3(world)) < 0.0F;
    for (v3d::brep::Index face = 0; face < shown.faceCount(); face++) {
        for (const std::array<v3d::brep::Index, 3>& corners : v3d::brep::triangulateFace(shown, face)) {
            Triangle& made = triangles_.emplace_back(Triangle{ points[corners[0]], points[corners[1]], points[corners[2]] });
            if (mirrored) {
                std::swap(made[1], made[2]);
            }
        }
    }
    if (!points.empty()) {
        const glm::vec3 sides = high - low;
        size_ = std::max({ sides.x, sides.y, sides.z });
    }
}

/**
 **/
glm::vec3 Surface::normal(const Triangle& triangle) {
    return glm::cross(triangle[1] - triangle[0], triangle[2] - triangle[0]);
}

/**
 **/
std::optional<Surface::Place> Surface::under(const v3d::type::geometry::Ray& ray, bool facing) const {
    const Triangle* nearest = nullptr;
    float distance = std::numeric_limits<float>::max();
    for (const Triangle& triangle : triangles_) {
        float met = 0.0F;
        if (ray.intersects(triangle[0], triangle[1], triangle[2], &met) && met < distance &&
            (!facing || glm::dot(normal(triangle), ray.direction()) < 0.0F)) {
            distance = met;
            nearest = &triangle;
        }
    }
    if (nearest == nullptr) {
        return std::nullopt;
    }
    return Place{ .point = ray.point(distance), .normal = glm::normalize(normal(*nearest)) };
}

/**
 **/
std::optional<glm::vec3> Surface::middle(const v3d::type::geometry::Ray& ray) const {
    /** A distance along the ray, and whether the ray enters there rather than leaves. **/
    using Crossing = std::pair<float, bool>;
    std::vector<Crossing> crossings;
    for (const Triangle& triangle : triangles_) {
        float met = 0.0F;
        if (ray.intersects(triangle[0], triangle[1], triangle[2], &met)) {
            crossings.emplace_back(met, glm::dot(normal(triangle), ray.direction()) < 0.0F);
        }
    }
    if (crossings.empty()) {
        return std::nullopt;
    }
    std::ranges::sort(crossings);
    const Crossing first = crossings.front();
    const auto last = std::ranges::find_if(crossings, [&first](const Crossing& each) { return each.second != first.second; });
    return ray.point(last == crossings.end() ? first.first : (first.first + last->first) / 2.0F);
}

/**
 **/
float Surface::size() const noexcept {
    return size_;
}

};  // namespace v3d::editor::tool
