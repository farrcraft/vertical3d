/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::render {

/**
 * A mesh as a renderer draws it: every vertex's point, and three corners for each triangle.
 **/
struct Triangles {
    std::vector<glm::vec3> points;
    std::vector<std::int32_t> indices;

    /**
     * A mesh cut into triangles. A renderer draws a polygon only when it is flat and convex,
     * which a face with more than three corners need not be, so every face is cut into the
     * triangles brep::triangulateFace() gives. Those wind the other way from the face's loop, and
     * are turned back to wind as the loop does.
     *
     * @return no indices when no face makes a triangle
     **/
    static Triangles of(const v3d::brep::BRep& mesh);
};

};  // namespace v3d::editor::render
