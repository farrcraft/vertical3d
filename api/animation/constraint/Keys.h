/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace v3d::animation::constraint {

/**
 * What a clip keys of the constraints of a skeleton or a rig.
 **/
struct Keys final {
    /**
     * One number of a constraint, keyed.
     **/
    struct Number final {
        std::uint16_t constraint{ 0 };  /**< into the skeleton's or the rig's constraints **/
        std::uint16_t index{ 0 };       /**< into the constraint's numbers **/
        Channel::Interpolation interpolation{ Channel::Interpolation::Linear };
        std::vector<float> times;       /**< in seconds, rising **/

        /**
         * One value for each key, or three for a cubic spline: the in tangent, the value and the
         * out tangent.
         **/
        std::vector<float> values;
    };

    /**
     * One switch of a constraint, held from each key to the next.
     **/
    struct Switch final {
        std::uint16_t constraint{ 0 };  /**< into the skeleton's or the rig's constraints **/
        std::uint16_t index{ 0 };       /**< into the constraint's switches **/
        std::vector<float> times;       /**< in seconds, rising **/
        std::vector<bool> values;       /**< one for each time **/
    };

    /**
     * A moment a clip puts springs at rest.
     **/
    struct Reset final {
        std::optional<std::uint16_t> constraint{};  /**< into the skeleton's or the rig's constraints, or none for every one **/
        float time{ 0.0F };                         /**< in seconds **/
    };

    std::vector<Number> numbers{};
    std::vector<Switch> switches{};
    std::vector<Reset> resets{};  /**< for a Mixer to report, and Springs to follow **/
};

};  // namespace v3d::animation::constraint
