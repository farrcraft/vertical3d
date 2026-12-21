/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mixer.h"

#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>

#include <span>

namespace v3d::ecs::component {

void advance(Mixer* mixer, float step) {
    mixer->mixer.step(step, mixer->clips ? std::span<const animation::Clip>(*mixer->clips) : std::span<const animation::Clip>());
}

void advance(entt::registry& registry, float step) {
    for (auto [entity, mixer] : registry.view<Mixer>().each()) {
        advance(&mixer, step);
    }
}

Mixer interpolate(const Mixer& from, const Mixer& to, float alpha) {
    return { .mixer = animation::interpolate(from.mixer, to.mixer, alpha), .clips = to.clips };
}

};  // namespace v3d::ecs::component
