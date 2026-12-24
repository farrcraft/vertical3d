/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Skeleton.h>
#include <api/animation/constraint/Values.h>

#include <span>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation {

/**
 * Every joint's translation, rotation and scale, local to its parent, in the skeleton's order.
 * It also holds the values the skeleton's constraints solve with. Sampling a clip at a time gives
 * one.
 *
 * The joints are as the clips put them. solve() works out where the constraints put them, and
 * leaves the pose as it is.
 **/
struct Pose final {
    /**
     * One joint's translation, rotation and scale, local to its parent.
     **/
    struct Joint final {
        glm::vec3 translation{ 0.0F };
        glm::quat rotation = glm::identity<glm::quat>();
        glm::vec3 scale{ 1.0F };
    };

    std::vector<Joint> joints;
    std::vector<constraint::Values> constraints{};  /**< one for each of the skeleton's constraints, in its order **/
};

/**
 * @return the skeleton standing in its rest pose, the base a clip that animates only some
 *         joints is sampled over
 **/
Pose rest(const Skeleton& skeleton);

/**
 * Two poses mixed: translations and scales lerped, rotations slerped the short way round. A
 * weight of 0 is the first exactly and 1 the second. Poses of different sizes give the first.
 *
 * Constraints' numbers are lerped. A switch cannot be mixed, so it is the first's at a weight up to
 * one half and the second's above it. Poses with different numbers of constraints keep the first's.
 **/
Pose blend(const Pose& from, const Pose& to, float weight);

/**
 * Two poses mixed joint by joint, each joint by the weight times its weight in the mask. A joint
 * past the mask's end has a mask weight of 0, so a mask that names only an arm moves only the
 * arm. A joint's weight is held between 0 and 1, and a weight that is not finite is 0. A joint
 * weighted 0 is the first's exactly and one weighted 1 the second's. A constraint is weighed as the
 * first joint it poses. Poses of different sizes give the first.
 **/
Pose blend(const Pose& from, const Pose& to, std::span<const float> mask, float weight);

/**
 * The change from a reference pose to a pose, joint by joint: the translation the pose moved by,
 * the rotation it turned by after the reference's, and the factor its scale grew by. A change is a
 * pose, and a joint that did not change is the default joint. A reference scale of 0 on an axis
 * gives a factor of 1 on that axis. A constraint's change is how far each of its numbers went, and
 * its switches are the pose's. Poses of different sizes give a change of nothing, as many
 * joints as the pose has.
 *
 * Sampling a clip and taking its difference from a reference, such as the clip's own first frame,
 * makes the clip additive.
 **/
Pose difference(const Pose& pose, const Pose& reference);

/**
 * A change added on top of a base: each translation moved by the weighted change, each rotation
 * turned by the change slerped from no turn, and each scale grown by the factor lerped from 1. A
 * weight of 1 adds a change to its reference and gives the pose it was taken from. The weight is
 * held between 0 and 1, and a weight that is not finite is 0. A constraint's numbers are moved by
 * the weighted change, and its switches are the base's. Two changes added in either order
 * give one pose, except that two turns about different axes give a different pose in each order. A
 * change of a different size from the base gives the base.
 **/
Pose add(const Pose& base, const Pose& change, float weight);

/**
 * A change added on top of a base joint by joint, each joint by the weight times its weight in
 * the mask, as the masked blend weighs them.
 **/
Pose add(const Pose& base, const Pose& change, std::span<const float> mask, float weight);

/**
 * The matrices a vertex is skinned by before any constraint: each joint made global through its
 * parents and the skeleton's root, then times its inverse bind. A skeleton at the pose it was
 * bound in gives the identity for every joint.
 *
 * @param skeleton the joints, their parents and their inverse binds
 * @param pose the local transforms. A joint past its end uses the skeleton's rest transform.
 * @param out resized to the skeleton's joints, so a caller can reuse one across frames
 **/
void palette(const Skeleton& skeleton, const Pose& pose, std::vector<glm::mat4>* out);

};  // namespace v3d::animation
