/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/evaluation/Placed.h>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::chain {

/**
 * How a joint is turned: the space it is turned in, its matrix there, and the way its axis runs.
 *
 * A 2D joint is turned in its figure's plane, so it stays in it whatever the figure's own matrix
 * is. Any other joint is turned in the world.
 **/
struct Turning final {
    /**
     * @param along the joint's axis in its own space, with a length of 1
     **/
    Turning(const scene::evaluation::Placed& placed, const glm::vec3& along);

    /**
     * @return the direction from the joint to a place in the world, as long as the distance
     **/
    glm::vec3 toward(const glm::vec3& place) const;

    /**
     * @return the joint's world matrix once its axis runs a way, which is a direction in the space
     **/
    glm::mat4 turned(const glm::vec3& way) const;

    glm::mat4 space;
    glm::mat4 matrix;
    glm::vec3 axis;     /**< in the space, and as long as one unit along the joint's axis **/
};

};  // namespace v3d::editor::command::chain
