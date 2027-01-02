/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::brep::weight {

/**
 * How transferWithin() finds a point's place on another mesh, and which groups take its weights.
 **/
struct Within {
    /**
     * Two places nearer than this count as one, as a fraction of the longest side of the box round
     * the other mesh. It allows for the rounding of a point that a matrix has moved.
     **/
    static constexpr float SAME_PLACE = 1.0e-4F;

    /**
     * A weight group of the mesh that takes the weights of one of the other mesh.
     **/
    struct Pair {
        Index own = 0;
        Index other = 0;
    };

    /**
     * Takes a point from the space of the mesh to the space of the other.
     **/
    glm::mat4 toSource{ 1.0F };

    /**
     * How far from the other mesh's surface a point may be, in the space of the other mesh. A point
     * on the surface is taken at a distance of 0 too.
     **/
    float distance = 0.0F;

    /**
     * The groups that match. Several of the other mesh's can give to one of the mesh's, which then
     * has the sum of their weights. The weights of a group in no pair are not taken.
     **/
    std::vector<Pair> groups;
};

};  // namespace v3d::brep::weight
