/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <vector>

namespace v3d::brep::weight {

/**
 * What automatic() did, and what it could not weigh.
 **/
struct Weighed {
    /**
     * Whether a weight changed.
     **/
    bool changed = false;

    /**
     * The groups of the joints that have no part of a bone in the mesh, in the order the joints
     * were given. No point was weighed by them.
     **/
    std::vector<Index> outside;

    /**
     * The points that no joint reaches through the mesh, in the order they were given. Each keeps
     * the weights it had.
     **/
    std::vector<Index> unweighed;
};

};  // namespace v3d::brep::weight
