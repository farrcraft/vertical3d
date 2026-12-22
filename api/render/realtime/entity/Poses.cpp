/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Poses.h"

#include <api/render/realtime/resource/MeshRegistry.h>
#include <api/render/realtime/component/Mesh.h>
#include <api/animation/Mixer.h>
#include <api/animation/Pose.h>
#include <api/animation/Solved.h>

#include <api/ecs/Previous.h>
#include <api/ecs/component/Mixer.h>
#include <api/ecs/component/Transform.h>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace v3d::render::realtime::entity {

namespace {

/**
 * Pose a skin by its clips as a mixer plays them over the rest pose, then by its constraints with
 * the mixer's springs.
 **/
void solve(const resource::MeshRegistry::Skin& skin, const ecs::component::Mixer& playing, animation::Solved* solved) {
    animation::Pose pose = animation::rest(skin.skeleton);
    animation::sample(playing.mixer, skin.clips, &pose);
    animation::solve(skin.skeleton, pose, playing.springs, solved);
}

};  // namespace

/**
 **/
const std::vector<glm::mat4>& Poses::palette() const noexcept {
    return palette_;
}

/**
 **/
std::optional<uint32_t> Poses::firstJoint(entt::entity entity) const {
    for (const std::pair<entt::entity, uint32_t>& start : starts_) {
        if (start.first == entity) {
            return start.second;
        }
    }
    return std::nullopt;
}

/**
 **/
void Poses::add(entt::entity entity, const std::vector<glm::mat4>& joints) {
    starts_.emplace_back(entity, static_cast<uint32_t>(palette_.size()));
    palette_.insert(palette_.end(), joints.begin(), joints.end());
}

/**
 **/
Poses poses(const entt::registry& registry, float alpha, const resource::MeshRegistry& meshes) {
    Poses result;
    std::vector<glm::mat4> joints;
    animation::Solved solved;
    auto view = registry.view<const ecs::component::Transform, const component::Mesh>();
    for (const entt::entity entity : view) {
        const resource::MeshRegistry::Entry* entry = meshes.resolve(view.get<const component::Mesh>(entity).mesh);
        if (entry == nullptr || !entry->skin) {
            continue;
        }
        const resource::MeshRegistry::Skin& skin = *entry->skin;
        if (registry.all_of<ecs::component::Mixer>(entity)) {
            solve(skin, ecs::interpolated<ecs::component::Mixer>(registry, entity, alpha), &solved);
        } else {
            animation::solve(skin.skeleton, animation::rest(skin.skeleton), &solved);
        }
        animation::palette(skin.skeleton, solved, &joints);
        result.add(entity, joints);
    }
    return result;
}

};  // namespace v3d::render::realtime::entity
