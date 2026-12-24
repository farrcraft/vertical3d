/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Physics.h>

namespace v3d::animation::internal {

/**
 * What a damped spring does over one step, worked out exactly, so it is stable however stiff the
 * spring is and however long the step.
 **/
class Damped final {
 public:
    /**
     * @param tuning the strength, the damping and a mass above 0
     * @param seconds the step, above 0
     **/
    Damped(const constraint::Physics::Tuning& tuning, float seconds);

    /**
     * Move a spring on.
     *
     * @tparam Value a number or a vector
     * @param push the speed gained in a second from outside, held for the step
     * @param offset how far it is from rest
     * @param velocity how fast the offset changes
     **/
    template <typename Value>
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - how far, then how fast
    void advance(const Value& push, Value* offset, Value* velocity) const {
        const Value from = *offset;
        const Value speed = *velocity;
        *offset = (from * kept_) + (speed * carried_) + (push * pushed_);
        *velocity = (from * pulled_) + (speed * slowed_) + (push * carried_);
    }

 private:
    float kept_;     /**< of the offset, what is left of it **/
    float carried_;  /**< of the velocity, how far it takes the offset **/
    float pushed_;   /**< of the push, how far it takes the offset **/
    float pulled_;   /**< of the offset, the velocity it gives **/
    float slowed_;   /**< of the velocity, what is left of it **/
};

};  // namespace v3d::animation::internal
