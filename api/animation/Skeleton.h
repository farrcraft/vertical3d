/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Solver.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation {

/**
 * The joints that deform a skinned model, and the constraints that pose them after its clips have.
 *
 * Joints are held in an order where every parent precedes its children, so that a pose can be
 * made global in one pass from the front. A joint's rest pose is local to its parent, or to
 * root for a joint with none.
 **/
struct Skeleton final {
    /**
     * One joint: its name, its parent, its rest pose and its inverse bind.
     **/
    struct Joint final {
        std::string name;
        int32_t parent{ -1 };  /**< an index into joints, always lower than this one's, or -1 **/
        glm::vec3 translation{ 0.0F };
        glm::quat rotation = glm::identity<glm::quat>();
        glm::vec3 scale{ 1.0F };

        /**
         * Takes a vertex from the space the model's vertices are in to this joint's own, as
         * the joint stood when the model was bound to it.
         **/
        glm::mat4 inverseBind{ 1.0F };
    };

    std::vector<Joint> joints;

    /**
     * Where the root joints stand: whatever the file put above the skeleton, such as an
     * armature's scale, which no clip animates.
     **/
    glm::mat4 root{ 1.0F };

    /**
     * What poses the joints after the clips have, in the order they solve. None is null.
     **/
    std::vector<boost::shared_ptr<const constraint::Solver>> constraints{};

    /**
     * @return whether the skeleton has no joints, as for a static model
     **/
    bool empty() const noexcept;
};

};  // namespace v3d::animation
