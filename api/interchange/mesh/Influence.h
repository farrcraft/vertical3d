/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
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

/**
 * The influences of a point with the most weight, in the order they are listed in and with weights
 * that sum to one. Of influences that tie, the one listed first is kept. A weight that is not above
 * 0 is left out.
 *
 * @param influences the point's joints and weights
 * @param count how many to keep at most
 **/
Influences largest(const Influences& influences, std::size_t count);

};  // namespace v3d::interchange::mesh
