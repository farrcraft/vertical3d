/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <vector>

/**
 * A mesh's weights: the groups its points are in, how much of each, and the functions that change
 * them.
 **/
namespace v3d::brep::weight {

/**
 * One group a point is in, and its weight there.
 *
 * group is the group's place in BRep::groups(). weight is above 0 and at most 1. A point whose
 * weight in a group would be 0 is not in the group.
 **/
struct Influence {
    Index group = 0;
    float weight = 0.0F;

    bool operator==(const Influence& other) const = default;
};

/**
 * Every group one point is in, in group order, each group once. It is one value of the WEIGHTS
 * attribute. The weights need not sum to one.
 **/
using Influences = std::vector<Influence>;

};  // namespace v3d::brep::weight
