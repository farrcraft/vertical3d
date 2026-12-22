/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::animation::internal {

/**
 * How a chain of two joints bends to put its tip at a distance from its start. Neither angle is
 * negative, and the two turn opposite ways: the first joint turns away from the target and the
 * second turns back towards it.
 **/
struct Chain final {
    /**
     * Below this fraction of its full reach, a chain's target is taken to stand on its start.
     **/
    static constexpr float NEAREST = 1e-5F;

    float away{ 0.0F };  /**< from the line to the target to the first joint's length, in radians **/
    float back{ 0.0F };  /**< from the first joint's length to the second's, in radians. 0 is straight **/

    /**
     * Bend a chain. One that cannot reach the distance is straight when it is too far, and folded
     * back on itself when it is too near.
     *
     * @param first the first joint's length
     * @param second the second joint's length
     * @param distance from the chain's start to where its tip goes
     **/
    static Chain bent(float first, float second, float distance);

    /**
     * How far from its start a chain puts its tip, slowing as it nears its full reach. The tip
     * leaves the target when the softness is left of the reach, and the chain is straight once the
     * target is the softness past it.
     *
     * @param distance from the chain's start to its target
     * @param reach the length of the straight chain
     * @param softness a fraction of the reach, held between 0 and 1. One that is not finite is 0
     **/
    static float softened(float distance, float reach, float softness);

    /**
     * How much a joint grows along its length to put its tip on a target, mixed by a weight. It is
     * 1 for a joint with no length, and for one that may not change the way it would have to.
     *
     * @param length the joint's length
     * @param distance from the joint to its target
     * @param compress whether it may shrink
     * @param stretch whether it may grow
     * @param weight from 0 to 1
     **/
    static float growth(float length, float distance, bool compress, bool stretch, float weight);
};

};  // namespace v3d::animation::internal
