/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::render {

/**
 * A mesh as a renderer draws it: every vertex's point, three corners for each triangle, and the
 * normals, texture coordinates and colours the mesh holds.
 **/
struct Triangles {
    /**
     * Values a mesh gives its triangles: one for each point, where every corner at a point holds
     * the same value, or else one for each corner of each triangle, in the order of the indices.
     **/
    template <typename T>
    struct Varying {
        std::vector<T> values;
        /** Whether there is a value for each corner rather than for each point. **/
        bool corners = false;

        bool operator==(const Varying& other) const = default;
    };

    std::vector<glm::vec3> points;
    std::vector<std::int32_t> indices;
    /**
     * The normal each corner is lit by, as brep::cornerNormals() gives it. Nothing when every
     * face is flat and no corner holds a custom normal, since a renderer then lights each
     * triangle by its own normal.
     **/
    std::optional<Varying<glm::vec3>> normals;
    /** The mesh's first Uv attribute on corners, or nothing when it has none. **/
    std::optional<Varying<glm::vec2>> uvs;
    /**
     * The mesh's first Color attribute on corners or points, in the mesh's order, without its
     * alpha, or nothing when it has none. One on points always has a value for each point.
     **/
    std::optional<Varying<glm::vec3>> colors;

    /**
     * A mesh cut into triangles. A renderer draws a polygon only when it is flat and convex,
     * which a face with more than three corners need not be, so every face is cut into the
     * triangles brep::triangulateFace() gives. Those wind the other way from the face's loop, and
     * are turned back to wind as the loop does.
     *
     * A point no face uses has the type's zero for a value a corner gives.
     *
     * @return no indices when no face makes a triangle
     **/
    static Triangles of(const v3d::brep::BRep& mesh);
};

};  // namespace v3d::editor::render
