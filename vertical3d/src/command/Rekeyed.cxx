/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Rekeyed.h"

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <vector>

#include <glm/ext/quaternion_float.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

namespace {

/**
 * The paths of a rotation's three angles, in the order of the axes.
 **/
constexpr std::array<const char*, 3> ANGLES = { "rotation.x", "rotation.y", "rotation.z" };

};  // namespace

/**
 **/
std::vector<Rekeyed> rekeyedRotation(const scene::Scene& scene, const scene::item::Item& item, scene::item::Item::Order order,
    const glm::quat& turned) {
    const scene::Curves curves = scene.curves(item.id());
    std::vector<Rekeyed> changed;
    std::vector<float> frames;
    for (const char* path : ANGLES) {
        const auto found = curves.find(path);
        const v3d::animation::Curve before = found == curves.end() ? v3d::animation::Curve() : found->second;
        changed.push_back({ .path = path, .before = before, .after = before });
        std::ranges::transform(before.keys(), std::back_inserter(frames), &v3d::animation::Curve::Key::frame);
    }
    if (frames.empty()) {
        return {};
    }
    std::ranges::sort(frames);
    const auto repeated = std::ranges::unique(frames, [](float first, float second) { return std::abs(second - first) < v3d::animation::Curve::SAME_FRAME; });
    frames.erase(repeated.begin(), repeated.end());

    glm::vec3 near(0.0F);
    for (const float frame : frames) {
        near = scene::eulerNear(turned * scene.evaluate(frame).pose(item).placement.rotation, near, order);
        for (std::size_t axis = 0; axis < ANGLES.size(); axis++) {
            changed[axis].after.set(frame, near[static_cast<glm::length_t>(axis)]);
        }
    }
    return changed;
}

};  // namespace v3d::editor::command
