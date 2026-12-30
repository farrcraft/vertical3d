/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Channel.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace v3d::interchange::rig::write::internal {

/**
 * One channel of an animation: what it keys, and its keys.
 **/
struct Track final {
    /**
     * What is keyed: a path of a node, as "rotation", or a pointer without a node.
     **/
    struct Target final {
        std::optional<std::size_t> node{};
        std::string path{};

        bool operator==(const Target&) const = default;
    };

    Target target{};
    v3d::animation::Channel::Interpolation interpolation{ v3d::animation::Channel::Interpolation::Linear };
    std::vector<float> times{};
    std::vector<float> values{};  /**< width numbers a value, and three values a key for a cubic spline **/
    std::size_t width{ 1 };
    bool whole{ false };          /**< whether each value is a whole number, or a bool as 0 or 1 **/
};

};  // namespace v3d::interchange::rig::write::internal
