/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Forces.h"

#include <api/animation/Springs.h>
#include <api/ecs/component/Transform.h>

#include <glm/mat4x4.hpp>

namespace v3d::ecs {

animation::Springs::Motion motion(const entt::registry& registry, entt::entity entity, float step, const Forces& forces) {
    const component::Transform* transform = registry.try_get<component::Transform>(entity);
    return { .seconds = step,
        .place = transform != nullptr ? transform->matrix() : glm::mat4(1.0F),
        .wind = forces.wind,
        .gravity = forces.gravity };
}

};  // namespace v3d::ecs
