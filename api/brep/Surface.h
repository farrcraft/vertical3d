/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/geometry/AABBox.h>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "Attributes.h"
#include "BRep.h"
#include "Index.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep {

/**
 * A mesh's surface as triangles in a tree of boxes, which finds the place on it nearest to a point.
 **/
class Surface final {
 public:
    /**
     * A place on the surface, and the triangle it is on.
     **/
    struct Place {
        glm::vec3 point{ 0.0F };
        std::size_t triangle = 0;
    };

    /**
     * @param mesh the mesh whose faces the surface is
     * @param placed takes a point of the mesh to the space the surface is in
     **/
    explicit Surface(const BRep& mesh, const glm::mat4& placed = glm::mat4(1.0F));

    /**
     * @return whether the mesh has no triangle, so no place is nearest to anything
     **/
    bool empty() const noexcept;

    /**
     * The place on the surface nearest to a point, as the vertices of the triangle it is in and the
     * share of each. The shares sum to one. A vertex with no share is left out, so a place at a
     * vertex is that vertex alone. Of triangles that are equally near, the first one is used.
     *
     * The surface must not be empty.
     **/
    std::vector<Attributes::Weight> nearest(const glm::vec3& point) const;

    /**
     * The place nearest to a point on some of the triangles.
     *
     * @param point the point, in the space of the surface
     * @param within the greatest distance the place may be at
     * @param among whether each triangle counts, by its place in triangles()
     * @return the place, or nothing when no triangle that counts is that near
     **/
    std::optional<Place> nearest(const glm::vec3& point, float within, const std::vector<bool>& among) const;

    /**
     * The face the place nearest to a point is on. The surface must not be empty.
     **/
    Index faceNearest(const glm::vec3& point) const;

    /**
     * @return where each vertex of the mesh is, in the space of the surface
     **/
    const std::vector<glm::vec3>& positions() const noexcept;

    /**
     * @return the vertices of each triangle, wound as triangulateFace() winds them
     **/
    const std::vector<std::array<Index, 3>>& triangles() const noexcept;

 private:
    /**
     * A box of the tree. One with no child holds a run of triangles, and any other two boxes, the
     * one after it in the array and the one at second.
     **/
    struct Node {
        v3d::type::geometry::AABBox box;
        std::size_t first = 0;
        std::size_t count = 0;
        std::size_t second = 0;
    };

    /**
     * The nearest place found so far: its squared distance, its triangle and the corners' shares.
     **/
    struct Found {
        float distance;
        std::size_t triangle;
        std::array<float, 3> shares;
    };

    /**
     * How many triangles a box holds before it is divided.
     **/
    static constexpr std::size_t LEAF = 4;

    /**
     * Add the box of a run of triangles, and the boxes it is divided into.
     **/
    void divide(std::size_t first, std::size_t count);

    /**
     * Search a box and those it is divided into for a place nearer than the one found.
     * @param among whether each triangle counts, or null when every one does
     **/
    void search(std::size_t node, const glm::vec3& point, const std::vector<bool>* among, Found* found) const;

    /**
     * Take the place nearest to a point on one triangle, where it is nearer than the one found.
     **/
    void consider(std::size_t triangle, const glm::vec3& point, Found* found) const;

    glm::vec3 middle(std::size_t triangle) const;

    /**
     * @return the squared distance from a point to a box, which is 0 inside it
     **/
    static float distanceTo(const v3d::type::geometry::AABBox& box, const glm::vec3& point);

    std::vector<glm::vec3> positions_;
    std::vector<std::array<Index, 3>> triangles_;
    std::vector<Index> faces_;     // the face each triangle is of
    std::vector<std::size_t> order_;
    std::vector<Node> nodes_;
};

};  // namespace v3d::brep
