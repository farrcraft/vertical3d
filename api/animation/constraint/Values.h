/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace v3d::animation::constraint {

/**
 * The values one constraint solves with, which a clip can key and a game can set.
 *
 * What each number and switch means is its constraint's. The first of each means the same in every
 * constraint: the weight, and whether the constraint is on.
 **/
struct Values final {
    static constexpr std::size_t WEIGHT = 0;  /**< the number that holds the weight **/
    static constexpr std::size_t ON = 0;      /**< the switch that turns the constraint on **/

    std::uint16_t joint{ 0 };  /**< the joint a mask weighs the values by **/
    std::vector<float> numbers{};
    std::vector<bool> switches{};

    /**
     * @return the weight held between 0 and 1, and 0 for one that is missing or not finite
     **/
    float weight() const;

    /**
     * @return whether the constraint is on, false when the switch is missing
     **/
    bool on() const;
};

};  // namespace v3d::animation::constraint
