/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Spring.h>
#include <api/animation/constraint/Physics.h>

#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::internal {

/**
 * One step of a joint's springs, in the skeleton's or the rig's space. A rig's joint has a z of 0
 * throughout, and its turn is about z.
 **/
class Swing final {
 public:
    /**
     * The joint where its clips and the constraints before this one put it.
     **/
    struct Joint final {
        glm::vec3 origin{ 0.0F };
        glm::vec3 along{ 0.0F };  /**< the way its length points, of unit length, or 0 for none **/
        float length{ 0.0F };
        glm::quat frame = glm::identity<glm::quat>();  /**< its own turn, which the spring's is held in **/
    };

    /**
     * @param joint where it stands
     * @param tuning every number of it finite
     * @param translation how much of the offset is shown on each axis
     **/
    Swing(const Joint& joint, const constraint::Physics::Tuning& tuning, const glm::vec3& translation);

    /**
     * Move a joint's springs on. One at rest only notes where the joint stands, and one that is no
     * longer finite starts again.
     **/
    void advance(const Spring::Step& step, Spring* spring) const;

    /**
     * @return the tuning in a physics constraint's numbers, with one that is negative or not
     *         finite as 0
     **/
    static constraint::Physics::Tuning tuningOf(const std::vector<float>& numbers);

    /**
     * @return a direction of unit length, or 0 for one that has no length
     **/
    static glm::vec3 unit(const glm::vec3& direction);

    /**
     * @return whether a spring moves its joint at all
     **/
    static bool moves(const Spring& spring);

 private:
    /**
     * Move the turn and the stretch on.
     *
     * @param behind how far the joint's origin is from where it was, held to the limit
     * @param push the speed gained in a second from wind and gravity
     **/
    void turn(const Spring::Step& step, const glm::vec3& behind, const glm::vec3& push, Spring* spring) const;

    Joint joint_;
    constraint::Physics::Tuning tuning_;
    glm::vec3 translation_;
};

};  // namespace v3d::animation::internal
