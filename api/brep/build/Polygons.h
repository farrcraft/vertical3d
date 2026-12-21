/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Layer.h>

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::brep::build {

/**
 * Faces as a file holds them: a list of points, and each face as a run of indices into it.
 *
 * counts holds how many corners each face has, in order, and indices holds every face's
 * corners one face after another. A point may appear several times at the same position, as it
 * does where a file splits a vertex for its normals or texture coordinates.
 *
 * corners holds attributes on the faces' corners, each on the Corner domain with one value for
 * each entry of indices. mesh() keeps each value on the corner it was given for, so a value a
 * file split a point for stays on its corner when the point is welded.
 *
 * normals holds a normal for each entry of indices, or is empty. mesh() lights each corner by
 * the normal given for it, through setNormals().
 **/
struct Polygons {
    std::vector<glm::vec3> points;
    std::vector<std::uint32_t> counts;
    std::vector<std::uint32_t> indices;
    std::vector<Layer> corners;
    std::vector<glm::vec3> normals;

    /**
     * @return faces each given as its points in loop order, one point for every corner of
     *         every face. mesh() makes one vertex of the points two faces share
     **/
    static Polygons of(const std::vector<std::vector<glm::vec3>>& faces);
};

};  // namespace v3d::brep::build
