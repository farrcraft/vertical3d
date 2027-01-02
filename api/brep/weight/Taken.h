/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <vector>

namespace v3d::brep::weight {

/**
 * What transferWithin() did. Each list is in the order the points were given.
 **/
struct Taken {
    /**
     * The points near enough to the other mesh to take its weights, whether or not that changed
     * them.
     **/
    std::vector<Index> held;

    /**
     * The held points whose weights changed.
     **/
    std::vector<Index> changed;

    /**
     * The held points that lie on an outline of the other mesh, where that mesh has no point. Two
     * meshes that share the outline can part there when the other one bends.
     **/
    std::vector<Index> unpaired;
};

};  // namespace v3d::brep::weight
