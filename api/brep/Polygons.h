/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::brep {

/**
 * Faces as a file holds them: a list of points, and each face as a run of indices into it.
 *
 * counts holds how many corners each face has, in order, and indices holds every face's
 * corners one face after another. A point may appear several times at the same position, as it
 * does where a file splits a vertex for its normals or texture coordinates.
 **/
struct Polygons {
    std::vector<glm::vec3> points;
    std::vector<std::uint32_t> counts;
    std::vector<std::uint32_t> indices;

    /**
     * @return faces each given as its points in loop order, one point for every corner of
     *         every face. build() makes one vertex of the points two faces share
     **/
    static Polygons of(const std::vector<std::vector<glm::vec3>>& faces);
};

};  // namespace v3d::brep
