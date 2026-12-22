/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::internal {

/**
 * Any direction square to one.
 **/
glm::vec3 squareTo(const glm::vec3& direction);

/**
 * A share of the shortest turn from one direction to another.
 *
 * @param from of unit length
 * @param onto of unit length
 * @param axis square to from, to turn half a circle about
 * @param weight the share, from 0 to 1
 **/
glm::quat shortestTurn(const glm::vec3& from, const glm::vec3& onto, const glm::vec3& axis, float weight);

/**
 * The turn about a vector by its length in radians.
 **/
glm::quat turnOf(const glm::vec3& vector);

/**
 * The vector turnOf() makes a turn from, the short way round.
 *
 * @param turn of unit length
 **/
glm::vec3 vectorOf(const glm::quat& turn);

};  // namespace v3d::animation::internal
