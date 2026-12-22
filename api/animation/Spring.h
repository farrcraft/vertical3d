/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation {

/**
 * What one figure keeps for one of its constraints from each step to the next. That is how far the
 * joint is from where its clips and the constraints before put it, how fast it moves, and where it
 * stood.
 *
 * Any kind of constraint can keep its state here. One that keeps none leaves it at rest.
 **/
struct Spring final {
    /**
     * How a spring came to stand where it does.
     **/
    enum class State : std::uint8_t {
        Rest,     /**< it has not stepped, and its next step only notes where the joint stands **/
        Started,  /**< the last step was its first, so nothing before it is drawn **/
        Moving
    };

    /**
     * One step as a figure sees it, with everything in the skeleton's or the rig's own space.
     **/
    struct Step final {
        float seconds{ 0.0F };        /**< above 0 whenever a constraint is given the step **/

        /**
         * Takes a point where it stood in the figure's space at the last step to where it would be
         * now, had it stayed still in the world. The identity for a figure that has not moved.
         **/
        glm::mat4 moved{ 1.0F };
        glm::vec3 wind{ 0.0F };       /**< the way the wind blows, as long as the game gave it **/
        glm::vec3 gravity{ 0.0F };    /**< the way things fall, as long as the game gave it **/
    };

    glm::vec3 offset{ 0.0F };         /**< how far the joint is moved, in the figure's space **/
    glm::vec3 velocity{ 0.0F };       /**< of the offset, a second **/
    glm::vec3 turn{ 0.0F };           /**< how far it is turned: an axis in the joint's own frame, as long as the angle in radians **/
    glm::vec3 turning{ 0.0F };        /**< of the turn, a second **/
    float stretch{ 0.0F };            /**< how much longer it is, as a share of its length **/
    float stretching{ 0.0F };         /**< of the stretch, a second **/
    glm::vec3 joint{ 0.0F };          /**< where the joint stood before the spring moved it, at the last step **/
    glm::vec3 shown{ 0.0F };          /**< where it stood once moved **/
    glm::vec3 direction{ 0.0F };      /**< the way its length pointed once turned, of unit length, or 0 for none **/
    State state{ State::Rest };
};

};  // namespace v3d::animation
