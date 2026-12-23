/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include "Varying.h"

namespace v3d::editor::render {

/**
 * A mesh as a renderer draws it: every vertex's point, three corners for each triangle, and the
 * normals, texture coordinates and colours the mesh holds.
 *
 * A triangle winds counter-clockwise seen from outside, the reverse of a face's loop. The world is
 * right-handed, so RI and moya take that side as the front. A renderer tells the inside of glass
 * from the outside by it.
 **/
struct Triangles {
    /** The slot of a triangle that is in none. **/
    static constexpr std::int32_t NO_SLOT = -1;

    /** One of the mesh's attributes as floats, so many to a value. **/
    struct Named {
        /** The attribute's name on the mesh. **/
        std::string name;
        /** Whether a value is a colour, which is three floats, without its alpha. **/
        bool colour = false;
        std::uint32_t width = 1;
        /** The floats of every value, one value after another. **/
        std::vector<float> floats;
        /** Whether there is a value for each corner rather than for each point. **/
        bool corners = false;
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
     * The material slot each triangle is in, which is its face's, or NO_SLOT. Empty for a mesh of
     * no slots.
     **/
    std::vector<std::int32_t> slots;
    /** The attributes asked for, in the mesh's order. **/
    std::vector<Named> named;

    /**
     * A mesh cut into triangles. A renderer draws a polygon only when it is flat and convex,
     * which a face with more than three corners need not be, so every face is cut into the
     * triangles brep::triangulateFace() gives. Those wind the other way from the face's loop, and
     * are turned back to wind as the loop does.
     *
     * A point no face uses has the type's zero for a value a corner gives.
     *
     * @param names the attributes named holds. One the mesh does not have, or has on its edges, is
     *        left out. A flag or a whole number becomes a float
     * @return no indices when no face makes a triangle
     **/
    static Triangles of(const v3d::brep::BRep& mesh, const std::set<std::string>& names = {});
};

};  // namespace v3d::editor::render
