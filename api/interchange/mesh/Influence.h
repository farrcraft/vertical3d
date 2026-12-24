/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

namespace v3d::interchange::mesh {

/**
 * One joint that moves a point, by its place in the list of joints of the skin the mesh wears, and
 * how much of the point it moves. The weight is above 0.
 **/
struct Influence {
    std::uint32_t joint = 0;
    float weight = 0.0F;

    bool operator==(const Influence&) const = default;
};

/**
 * Every joint that moves one point, in the order of the skin's joints, each once. The weights need
 * not sum to one: a share is a weight divided by their sum.
 **/
using Influences = std::vector<Influence>;

/**
 * Add a joint's weight to a point's influences, in its place among them. A joint that is there
 * already gains the weight. A weight that is not above 0, or not finite, adds nothing.
 **/
void addInfluence(Influences* influences, const Influence& influence);

};  // namespace v3d::interchange::mesh
