/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Rig.h>

#include <cstdint>
#include <map>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig {

struct Clip;

/**
 * One figure's state at a time: its joints, what its slots show and in which colours, and the
 * order they are drawn in, and the values its constraints solve with. Sampling a clip gives one.
 *
 * It is as the clips left it. solve() works out what the constraints make of it, and leaves the
 * pose as it is.
 **/
struct Pose final {
    /**
     * A joint's place relative to its parent, as Joint holds it.
     **/
    struct Joint final {
        glm::vec2 translation{ 0.0F };
        float rotation{ 0.0F };
        glm::vec2 scale{ 1.0F };
        glm::vec2 shear{ 0.0F };
        rig::Joint::Inherit inherit{ rig::Joint::Inherit::Normal };
    };

    /**
     * What a slot shows.
     **/
    struct Slot final {
        std::int32_t attachment{ -1 };  /**< the index into the slot's names, or -1 for none **/
        glm::vec4 colour{ 1.0F };
        glm::vec3 dark{ 0.0F };

        /**
         * By mesh, an index into the rig's attachments: the weight of each of its targets. They
         * bend the mesh while the slot shows it. A mesh that is not here is not bent.
         **/
        std::map<std::uint32_t, std::vector<float>> deforms;

        /**
         * The attachment the sequence image is for, or -1 for none. Any other attachment shows
         * its setup image.
         **/
        std::int32_t sequenced{ -1 };
        std::uint32_t image{ 0 };  /**< the index into that attachment's images **/
    };

    std::vector<Joint> joints;
    std::vector<Slot> slots;
    std::vector<std::uint16_t> order;  /**< every slot once, the back first **/
    std::vector<animation::constraint::Values> constraints{};  /**< one for each of the rig's constraints, in its order **/
};

/**
 * @return the rig in its setup pose, the base a clip that keys only some of it is sampled over
 **/
Pose rest(const Rig& rig);

/**
 * Sample a clip, overwriting what it keys and leaving the rest of the pose as it is.
 *
 * A time before a track's first key holds that key, and one after its last holds the last. A
 * track that is malformed, or names a joint, slot, attachment or constraint the pose or rig lacks,
 * is skipped. A draw order key that does not list every slot once is skipped.
 *
 * @param rig the slots' names and the attachments, which the tracks index
 * @param clip the tracks to sample
 * @param time a time within the clip, in seconds
 * @param pose written to, sized by the caller, usually from rest()
 **/
void sample(const Rig& rig, const Clip& clip, float time, Pose* pose);

/**
 * Two poses mixed. Translations, scales, shears, colours and constraints' numbers are lerped,
 * and angles are mixed the short way round. Deform weights are lerped, from or to 0 for a mesh that
 * one of the poses does not bend. The attachments, the images of a sequence, the draw order,
 * constraints' switches and what each joint inherits cannot be mixed. Each comes from the pose with
 * more weight: from at a weight up to one half, and to above it. Poses of different sizes give the
 * first, and poses with different numbers of constraints keep the first's constraints.
 **/
Pose blend(const Pose& from, const Pose& to, float weight);

/**
 * Each joint's transform in the rig's space before any constraint, as a 2D affine matrix: the first
 * two columns are the joint's x and y axes and the third its origin.
 *
 * @param rig the joints, their parents and their setup transforms
 * @param pose the local transforms. A joint past its end uses its setup transform.
 * @param out resized to the rig's joints, so a caller can reuse one across frames
 **/
void world(const Rig& rig, const Pose& pose, std::vector<glm::mat3>* out);

};  // namespace v3d::animation::rig
