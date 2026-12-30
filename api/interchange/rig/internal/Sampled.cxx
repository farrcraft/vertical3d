/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Sampled.h"

#include <api/animation/Channel.h>
#include <api/interchange/rig/Extension.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <string>

namespace v3d::interchange::rig::internal {

namespace {

using Interpolation = v3d::animation::Channel::Interpolation;

};  // namespace

std::expected<Sampled, v3d::type::Failure> Sampled::read(const cgltf_animation_sampler& sampler, std::size_t width, const std::string& what, std::size_t run) {
    Sampled keys;
    keys.width = width;
    switch (sampler.interpolation) {
        case cgltf_interpolation_type_step:
            keys.interpolation = Interpolation::Step;
            break;
        case cgltf_interpolation_type_cubic_spline:
            keys.interpolation = Interpolation::CubicSpline;
            break;
        default:
            keys.interpolation = Interpolation::Linear;
            break;
    }
    if (sampler.input == nullptr || sampler.output == nullptr || sampler.input->count == 0) {
        return v3d::type::fail("the keys of " + what + " have no times or no values");
    }
    keys.times = floats(*sampler.input);
    if (!std::is_sorted(keys.times.begin(), keys.times.end())) {
        return v3d::type::fail("the keys of " + what + " are not in the order of their times");
    }
    if (cgltf_num_components(sampler.output->type) != width) {
        return v3d::type::fail("the keys of " + what + " are not " + std::to_string(width) + " numbers each");
    }
    keys.values = floats(*sampler.output);
    if (keys.values.size() != keys.times.size() * width * keys.perKey() * run) {
        return v3d::type::fail("the keys of " + what + " do not each have a value");
    }
    return keys;
}

std::expected<Sampled, v3d::type::Failure> Sampled::readSteps(const cgltf_animation_sampler& sampler, const std::string& what) {
    std::expected<Sampled, v3d::type::Failure> keys = read(sampler, 1, what);
    if (keys && keys->interpolation == Interpolation::CubicSpline) {
        return v3d::type::fail("the keys of " + what + " are a cubic spline, which only numbers that mix can be");
    }
    return keys;
}

std::size_t Sampled::perKey() const {
    return interpolation == Interpolation::CubicSpline ? 3 : 1;
}

const float* Sampled::value(std::size_t key) const {
    return &values[((key * perKey()) + (perKey() == 3 ? 1 : 0)) * width];
}

const float* Sampled::stepAt(float time) const {
    const auto after = std::upper_bound(times.begin(), times.end(), time);
    return value(after == times.begin() ? 0 : static_cast<std::size_t>(after - times.begin()) - 1);
}

};  // namespace v3d::interchange::rig::internal
