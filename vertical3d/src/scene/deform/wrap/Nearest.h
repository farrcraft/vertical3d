/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <array>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include "Binding.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 * Finds the place on some triangles nearest to a point, with the triangles in a tree of boxes.
 **/
class Nearest final {
 public:
    using Triangle = std::array<v3d::brep::Index, 3>;

    /**
     * @param positions where each vertex is. They must outlive this
     * @param triangles at least one, each three places in positions
     **/
    Nearest(std::span<const glm::vec3> positions, const std::vector<Triangle>& triangles);

    /**
     * @return the place nearest to a point. Of triangles that are equally near, it is on the first
     **/
    Binding::Place to(const glm::vec3& point) const;

 private:
    /**
     * A box of the tree, round a run of triangles. One that is divided holds two others, the one
     * after it in the array and the one at second.
     **/
    struct Box final {
        glm::dvec3 low{ 0.0 };
        glm::dvec3 high{ 0.0 };
        std::size_t first = 0;
        std::size_t count = 0;
        std::size_t second = 0;     /**< or 0 for a box that is not divided **/
    };

    /**
     * The nearest place found so far, and its squared distance.
     **/
    struct Found final {
        double distance = std::numeric_limits<double>::max();
        std::size_t triangle = 0;
        std::array<double, 3> shares{};
    };

    /**
     * How many triangles a box holds before it is divided.
     **/
    static constexpr std::size_t LEAF = 4;

    void divide(std::size_t first, std::size_t count);
    void search(std::size_t box, const glm::dvec3& point, Found* found) const;
    void consider(std::size_t triangle, const glm::dvec3& point, Found* found) const;
    glm::dvec3 corner(std::size_t triangle, std::size_t corner) const;

    std::span<const glm::vec3> positions_;
    std::vector<Triangle> triangles_;
    std::vector<std::size_t> order_;
    std::vector<Box> boxes_;
};

};  // namespace v3d::editor::scene::deform::wrap
