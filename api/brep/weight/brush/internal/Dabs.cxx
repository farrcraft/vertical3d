/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Dabs.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/internal/Surface.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::brush::internal {

/**
 **/
Dabs::Dabs(const BRep& shown, const glm::mat4& world, const Brush& brush, const std::optional<Eye>& eye) :
    surface_(shown, world),
    brush_(brush),
    shares_(shown.vertexCount(), 0.0F),
    facing_(surface_.triangles().size(), true),
    crossed_(surface_.triangles().size(), 0) {
    join();
    if (eye) {
        face(*eye, glm::determinant(glm::mat3(world)) < 0.0F);
    }
}

/**
 **/
void Dabs::join() {
    using Entry = std::tuple<Index, Index, std::size_t, std::size_t>;
    const std::vector<std::array<Index, 3>>& triangles = surface_.triangles();
    std::vector<Entry> entries;
    entries.reserve(triangles.size() * 3);
    for (std::size_t triangle = 0; triangle < triangles.size(); triangle++) {
        for (std::size_t corner = 0; corner < 3; corner++) {
            const auto [low, high] = std::minmax(triangles[triangle][corner], triangles[triangle][(corner + 1) % 3]);
            entries.emplace_back(low, high, triangle, corner);
        }
    }
    std::ranges::sort(entries);
    edges_.resize(triangles.size());
    sharing_.reserve(entries.size());
    for (const Entry& entry : entries) {
        sharing_.push_back(std::get<2>(entry));
    }
    for (std::size_t first = 0; first < entries.size();) {
        std::size_t end = first + 1;
        while (end < entries.size() && std::get<0>(entries[end]) == std::get<0>(entries[first]) && std::get<1>(entries[end]) == std::get<1>(entries[first])) {
            end++;
        }
        for (std::size_t at = first; at < end; at++) {
            edges_[std::get<2>(entries[at])][std::get<3>(entries[at])] = { first, end };
        }
        first = end;
    }
}

/**
 **/
void Dabs::face(const Eye& eye, bool mirrored) {
    const std::vector<glm::vec3>& positions = surface_.positions();
    for (std::size_t triangle = 0; triangle < facing_.size(); triangle++) {
        const std::array<Index, 3>& corners = surface_.triangles()[triangle];
        const glm::vec3& first = positions[corners[0]];
        const glm::vec3 normal = glm::cross(positions[corners[1]] - first, positions[corners[2]] - first) * (mirrored ? -1.0F : 1.0F);
        // a triangle with no area faces no way, and is crossed to reach those beyond it
        facing_[triangle] = normal == glm::vec3(0.0F) || glm::dot(normal, eye.parallel ? eye.at : eye.at - first) > 0.0F;
    }
}

/**
 **/
void Dabs::set(const glm::vec3& point) {
    const std::optional<weight::internal::Surface::Place> middle = surface_.nearest(point, brush_.radius, facing_);
    if (!middle) {
        return;
    }
    if (!brush_.through) {
        follow(middle->triangle, middle->point);
        return;
    }
    for (std::size_t vertex = 0; vertex < shares_.size(); vertex++) {
        give(vertex, middle->point);
    }
}

/**
 **/
void Dabs::give(std::size_t vertex, const glm::vec3& middle) {
    shares_[vertex] = std::max(shares_[vertex], brush_.share(glm::distance(surface_.positions()[vertex], middle)));
}

/**
 **/
void Dabs::follow(std::size_t triangle, const glm::vec3& middle) {
    count_++;
    crossed_[triangle] = count_;
    open_.assign(1, triangle);
    while (!open_.empty()) {
        const std::size_t current = open_.back();
        open_.pop_back();
        const std::array<Index, 3>& corners = surface_.triangles()[current];
        for (std::size_t corner = 0; corner < corners.size(); corner++) {
            give(corners[corner], middle);
            if (distanceTo(corners[corner], corners[(corner + 1) % corners.size()], middle) > brush_.radius) {
                continue;
            }
            const auto& [first, end] = edges_[current][corner];
            for (std::size_t at = first; at < end; at++) {
                const std::size_t beyond = sharing_[at];
                if (facing_[beyond] && crossed_[beyond] != count_) {
                    crossed_[beyond] = count_;
                    open_.push_back(beyond);
                }
            }
        }
    }
}

/**
 **/
float Dabs::distanceTo(std::size_t from, std::size_t to, const glm::vec3& point) const {
    const glm::vec3& start = surface_.positions()[from];
    const glm::vec3 along = surface_.positions()[to] - start;
    const float square = glm::dot(along, along);
    const float part = square > 0.0F ? glm::clamp(glm::dot(point - start, along) / square, 0.0F, 1.0F) : 0.0F;
    return glm::distance(start + (along * part), point);
}

/**
 **/
const weight::internal::Surface& Dabs::surface() const noexcept {
    return surface_;
}

/**
 **/
const Brush& Dabs::brush() const noexcept {
    return brush_;
}

/**
 **/
const std::vector<float>& Dabs::shares() const noexcept {
    return shares_;
}

};  // namespace v3d::brep::weight::brush::internal
