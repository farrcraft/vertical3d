/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mixer.h"

#include <api/animation/Clip.h>
#include <api/animation/Mixer.h>
#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/Springs.h>
#include <api/ecs/Forces.h>

#include <span>

namespace v3d::ecs::component {

namespace {

std::span<const animation::Clip> clipsOf(const Mixer& mixer) {
    return mixer.clips ? std::span<const animation::Clip>(*mixer.clips) : std::span<const animation::Clip>();
}

/**
 * Where a mixer's clips put a skeleton's joints, over its rest pose.
 **/
animation::Pose sampled(const Mixer& mixer, const animation::Skeleton& skeleton) {
    animation::Pose pose = animation::rest(skeleton);
    animation::sample(mixer.mixer, clipsOf(mixer), &pose);
    return pose;
}

/**
 * @param solved where the constraints solve to, kept so that many mixers share its memory
 **/
void stepOne(Mixer* mixer, const animation::Springs::Motion& motion, animation::Solved* solved) {
    mixer->mixer.step(motion.seconds, clipsOf(*mixer));
    if (!mixer->skeleton || mixer->skeleton->constraints.empty()) {
        return;
    }
    mixer->springs.reset(mixer->mixer, clipsOf(*mixer));
    animation::step(*mixer->skeleton, sampled(*mixer, *mixer->skeleton), motion, &mixer->springs, solved);
}

};  // namespace

void advance(Mixer* mixer, float step) {
    advance(mixer, animation::Springs::Motion{ .seconds = step });
}

void advance(Mixer* mixer, const animation::Springs::Motion& motion) {
    animation::Solved solved;
    stepOne(mixer, motion, &solved);
}

void advance(entt::registry& registry, float step, const Forces& forces) {
    animation::Solved solved;
    for (auto [entity, mixer] : registry.view<Mixer>().each()) {
        stepOne(&mixer, motion(registry, entity, step, forces), &solved);
    }
}

void solve(const Mixer& mixer, animation::Solved* out) {
    if (!mixer.skeleton) {
        out->start(animation::Skeleton{}, animation::Pose{});
        return;
    }
    animation::solve(*mixer.skeleton, sampled(mixer, *mixer.skeleton), mixer.springs, out);
}

Mixer interpolate(const Mixer& from, const Mixer& to, float alpha) {
    return { .mixer = animation::interpolate(from.mixer, to.mixer, alpha),
        .clips = to.clips,
        .skeleton = to.skeleton,
        .springs = animation::interpolate(from.springs, to.springs, alpha) };
}

};  // namespace v3d::ecs::component
