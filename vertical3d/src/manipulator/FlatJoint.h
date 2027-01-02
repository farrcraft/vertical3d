/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Pose.h>

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::manipulator {

/**
 * A 2D joint a target moves, and the plane of its figure in the world.
 *
 * A motion is given in world space, and the joint takes the part of it that lies in its plane. Only
 * the joint's own numbers are written, and a number the motion does not change keeps its value to
 * the last bit. The rest and what the joint inherits are left alone.
 **/
class FlatJoint final {
 public:
    /**
     * @param evaluation where the joint and what is above it are, and the numbers the joint shows
     **/
    FlatJoint(const boost::shared_ptr<scene::item::flat::Joint>& joint, const scene::evaluation::Evaluation& evaluation);

    /**
     * @return where the joint is in the world
     **/
    glm::vec3 origin() const noexcept;

    /**
     * @return the joint's own translation, as each move has left it
     **/
    glm::vec2 translation() const noexcept;

    /**
     * @return the axes of the figure's plane in the world. x is the figure's own, y is square to it
     *         on the side of the figure's y, and z is square to the plane
     **/
    glm::quat plane() const;

    /**
     * @return the joint's own axes in the world, by the rule of plane(). A joint scaled to nothing
     *         gives the plane's
     **/
    glm::quat axes() const;

    /**
     * Move the joint and turn it, and multiply its own scale.
     *
     * A turn changes the joint's angle alone, so that its x axis turns by the part of the turn that
     * is about the plane's normal. A joint whose figure or parent is scaled to nothing is left as
     * it is.
     *
     * @param shift how far its origin moves in the world
     * @param turn the turn of its axes in the world
     * @param stretch what its own scale is multiplied by, of which z is not read. A scale keeps its
     *        sign, and is kept at the least a target allows or above it
     * @param least the least a scale may be, whichever its sign
     * @return whether the joint was written to, which one left as it is was not
     **/
    bool apply(const glm::vec3& shift, const glm::quat& turn, const glm::vec3& stretch, float least);

 private:
    /**
     * The axes two directions in the world make: the first, and a square one on the side of the
     * second. Directions that span no plane give the fallback.
     **/
    static glm::quat frame(const glm::vec3& along, const glm::vec3& beside, const glm::quat& fallback);

    /**
     * The joint with no scale, whose x axis is the one the joint's angle turns.
     **/
    scene::item::flat::Placement aim() const;

    boost::shared_ptr<scene::item::flat::Joint> joint_;
    scene::item::flat::Pose pose_;
    // from the figure's space to the world, with z of one unit square to the plane
    glm::mat4 plane_;
    // the parent in the figure's space, which is the identity for a joint with no 2D joint above it
    glm::mat3 parent_;
    glm::vec3 origin_;
    // whether the figure's plane is scaled to nothing on an axis
    bool collapsed_;
};

};  // namespace v3d::editor::manipulator
