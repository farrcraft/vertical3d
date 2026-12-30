/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/Channel.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <string>
#include <vector>

namespace v3d::interchange::rig::internal {

/**
 * A sampler's keys: the times, and the values of each key, width numbers a value and three
 * values a key for a cubic spline.
 **/
struct Sampled final {
    v3d::animation::Channel::Interpolation interpolation{ v3d::animation::Channel::Interpolation::Linear };
    std::vector<float> times;
    std::vector<float> values;
    std::size_t width{ 1 };

    /**
     * The keys of a sampler, each the given number of floats.
     *
     * @param sampler the sampler, whose accessors are read
     * @param width how many numbers a value has
     * @param what names what the keys are of, for the reason they are refused
     * @param run how many values stand for one, as a mesh's weights do, one for each of its targets
     * @return the keys, at least one, or why not: they have no times, their times do not rise, or
     *         they do not each have as many values of that width
     **/
    static std::expected<Sampled, v3d::type::Failure> read(const cgltf_animation_sampler& sampler, std::size_t width, const std::string& what,
        std::size_t run = 1);

    /**
     * Keys of a whole number or a choice, which cannot be mixed.
     **/
    static std::expected<Sampled, v3d::type::Failure> readSteps(const cgltf_animation_sampler& sampler, const std::string& what);

    /**
     * The values a key holds: one, or the in tangent, the value and the out tangent.
     **/
    std::size_t perKey() const;

    /**
     * The value of a key, the middle of three for a cubic spline.
     **/
    const float* value(std::size_t key) const;

    /**
     * The value held at a time: the last key at or before it, or the first before any.
     **/
    const float* stepAt(float time) const;
};

};  // namespace v3d::interchange::rig::internal
