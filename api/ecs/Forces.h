/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Springs.h>

#include <entt/entt.hpp>
#include <glm/vec3.hpp>

namespace v3d::ecs {

/**
 * What pushes on every entity's springs in one step. Each is a direction in the world, and its
 * length multiplies the wind or the gravity each physics constraint is set up with.
 **/
struct Forces final {
    glm::vec3 wind{ 1.0F, 0.0F, 0.0F };
    glm::vec3 gravity{ 0.0F, -1.0F, 0.0F };
};

/**
 * What an entity's springs go through in one step, standing at its component::Transform. An entity
 * with no Transform stands at the origin.
 *
 * @param registry the registry that holds the entity
 * @param entity the entity whose springs move
 * @param step how long the step is, in seconds
 * @param forces the wind and the gravity in the step
 **/
animation::Springs::Motion motion(const entt::registry& registry, entt::entity entity, float step, const Forces& forces);

};  // namespace v3d::ecs
