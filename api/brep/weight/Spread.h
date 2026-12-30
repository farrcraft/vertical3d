/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>

namespace v3d::brep::weight {

/**
 * How automatic() turns distances into weights.
 **/
struct Spread {
    /**
     * The most cells a grid may have along a mesh's longest side.
     **/
    static constexpr std::uint32_t GREATEST_RESOLUTION = 256;

    /**
     * The falloff a joint's share has unless another is given.
     **/
    static constexpr float FALLOFF = 4.0F;

    /**
     * The least distance in a mesh with an inside. It is small enough to tell the joints of a
     * character's finger apart.
     **/
    static constexpr float LEAST = 0.005F;

    /**
     * The least distance in a mesh with no inside, such as a flat one. Its joints lie in its
     * surface, where a smaller distance would make the weights of neighbouring points jump.
     **/
    static constexpr float LEAST_FLAT = 0.02F;

    /**
     * How many cells there are along the mesh's longest side, from 1 to GREATEST_RESOLUTION. Two
     * parts of the mesh are told apart only where the gap between them is wider than about two
     * cells. Twice as many cells take about ten times as long.
     **/
    std::uint32_t resolution = 128;

    /**
     * How fast a joint's share falls with distance, above 0. A joint twice as far as another has
     * its share divided by 2 to this power.
     **/
    float falloff = FALLOFF;

    /**
     * The least distance a point can be from a joint, as a fraction of the mesh's longest side,
     * above 0. Joints nearer than this count as equally near. A larger one gives a wider blend
     * where a joint lies in the surface, and takes detail from parts of the mesh that are thinner
     * than it. Nothing stands for LEAST, or for LEAST_FLAT in a mesh with no inside.
     **/
    std::optional<float> least;
};

};  // namespace v3d::brep::weight
