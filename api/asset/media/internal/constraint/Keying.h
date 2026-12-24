/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

// cgltf.h is a C header, and cpplint sorts it with the C system headers.
#include <cgltf.h>

#include <api/animation/constraint/Keys.h>
#include <api/type/Failure.h>

#include <expected>
#include <span>
#include <string>
#include <vector>

#include "Kind.h"

namespace v3d::asset::media::internal::constraint {

/**
 * What the animations of a file key of the constraints of one skeleton or rig.
 **/
class Keying final {
 public:
    using Keys = v3d::animation::constraint::Keys;

    /**
     * The resets one animation keys, in the places it keys events: a model's in resets and a rig's
     * in rigs[].resets.
     **/
    struct Resets final {
        std::vector<Keys::Reset> model;
        std::vector<std::vector<Keys::Reset>> rigs;  /**< by rig, and as long as the animation's own list **/
    };

    /**
     * @param kinds the constraints, in the order listed, which outlive this
     **/
    explicit Keying(std::span<const Kind> kinds);

    /**
     * Read the keys of one field of a constraint.
     *
     * @param sampler the channel's keys
     * @param pointer what the channel keys, whose last two parts say which constraint and field
     * @param keys given a track for each number of the field, or one for a switch
     * @return the time of the last key, or why not: there is no such constraint or field, or the
     *         keys are not as wide as it
     **/
    std::expected<float, v3d::type::Failure> read(const cgltf_animation_sampler& sampler, const std::string& pointer, Keys* keys) const;

    /**
     * Read the resets an animation keys. Whether each is for a constraint there is, is left to
     * check(), since one reader does not read both a file's model and its rigs.
     **/
    static std::expected<Resets, v3d::type::Failure> resets(const cgltf_animation& animation);

    /**
     * Check that each reset is for a spring there is, at a time in the order they are listed.
     **/
    std::expected<void, v3d::type::Failure> check(std::span<const Keys::Reset> resets) const;

 private:
    std::span<const Kind> kinds_;
};

};  // namespace v3d::asset::media::internal::constraint
