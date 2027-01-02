/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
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
 * What a straight chain bends about, which turns with its first joint: square to its length and to
 * the joint's x axis, or to its y axis when x runs along the chain.
 *
 * @param axes the joint's axes in the skeleton's space
 * @param along the way the chain runs, of unit length
 **/
glm::vec3 hingeOf(const glm::mat3& axes, const glm::vec3& along);

/**
 * The turn that takes a chain or a joint standing along one direction to another, with one side of
 * it towards a pole.
 *
 * @param from the direction it stands along, of unit length
 * @param onto the direction to the target, of unit length
 * @param axis square to from. The side that turns towards the pole is square to both
 * @param towards from its start to the pole, or nothing for the shortest turn. One in line with the
 *        target gives no side, and is not used
 * @param weight how much of the turn to make, from 0 to 1
 **/
glm::quat swing(const glm::vec3& from, const glm::vec3& onto, const glm::vec3& axis, const std::optional<glm::vec3>& towards, float weight);

/**
 * A joint turned where it stands.
 *
 * @param world the joint in the skeleton's space
 **/
glm::mat4 turned(const glm::mat4& world, const glm::quat& turn);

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
