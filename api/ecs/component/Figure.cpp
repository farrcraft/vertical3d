/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Figure.h"

#include <api/animation/Mixer.h>
#include <api/animation/Springs.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Layers.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/ecs/Forces.h>

#include <span>

namespace v3d::ecs::component {

namespace {

std::span<const animation::rig::Clip> clipsOf(const Figure& figure) {
    return figure.clips ? std::span<const animation::rig::Clip>(*figure.clips) : std::span<const animation::rig::Clip>();
}

/**
 * Where a figure's clips put it, over its rig's setup pose.
 **/
animation::rig::Pose sampled(const Figure& figure, const animation::rig::Rig& rig) {
    animation::rig::Pose pose = animation::rig::rest(rig);
    animation::rig::sample(rig, figure.mixer, clipsOf(figure), &pose);
    return pose;
}

/**
 * @param solved where the constraints solve to, kept so that many figures share its memory
 **/
void stepOne(Figure* figure, const animation::Springs::Motion& motion, animation::rig::Solved* solved) {
    figure->mixer.step(motion.seconds, clipsOf(*figure));
    if (!figure->rig || figure->rig->constraints.empty()) {
        return;
    }
    figure->springs.reset(figure->mixer, clipsOf(*figure));
    animation::rig::step(*figure->rig, sampled(*figure, *figure->rig), figure->skin, motion, &figure->springs, solved);
}

};  // namespace

void animate(Figure* figure, const animation::Springs::Motion& motion) {
    animation::rig::Solved solved;
    stepOne(figure, motion, &solved);
}

void animate(entt::registry& registry, float step, const Forces& forces) {
    animation::rig::Solved solved;
    for (auto [entity, figure] : registry.view<Figure>().each()) {
        stepOne(&figure, motion(registry, entity, step, forces), &solved);
    }
}

void solve(const Figure& figure, animation::rig::Solved* out) {
    if (!figure.rig) {
        out->start(animation::rig::Rig{}, animation::rig::Pose{});
        return;
    }
    animation::rig::solve(*figure.rig, sampled(figure, *figure.rig), figure.skin, figure.springs, out);
}

Figure interpolate(const Figure& from, const Figure& to, float alpha) {
    return { .mixer = animation::interpolate(from.mixer, to.mixer, alpha),
        .rig = to.rig,
        .clips = to.clips,
        .skin = to.skin,
        .springs = animation::interpolate(from.springs, to.springs, alpha) };
}

};  // namespace v3d::ecs::component
