/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Path.h"

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Laid.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Subject.h>
#include <api/animation/rig/internal/Figure.h>
#include <api/animation/rig/internal/Placed.h>
#include <api/curve/Basis.h>
#include <api/curve/Measured.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <set>
#include <variant>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat2x2.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig::constraint {

Path::Path(const Rig& rig, const Settings& settings) :
    Solver(constraintOf(rig, settings)),
    settings_(settings) {
}

const Path::Settings& Path::settings() const noexcept {
    return settings_;
}

animation::constraint::Constraint Path::constraintOf(const Rig& rig, const Settings& settings) {
    return { .name = settings.name,
        .reads = movers(rig, settings),
        .writes = settings.joints,
        .numbers = { settings.weight, settings.position, settings.spacing, settings.translation.x, settings.translation.y,
            settings.rotation, settings.offset },
        .switches = { settings.on } };
}

std::vector<std::uint16_t> Path::movers(const Rig& rig, const Settings& settings) {
    using Influence = attachment::Vertices::Influence;
    std::set<std::uint16_t> joints;
    for (const Skin& skin : rig.skins) {
        for (const auto& [name, index] : skin.attachments) {
            const attachment::Path* path = index < rig.attachments.size() ? std::get_if<attachment::Path>(&rig.attachments[index]) : nullptr;
            if (path == nullptr || name.first != settings.slot || settings.slot >= rig.slots.size()) {
                continue;
            }
            const std::vector<std::vector<Influence>>& points = path->vertices.influences;
            const auto unweighted = [](const std::vector<Influence>& point) {
                return std::ranges::none_of(point, [](const Influence& influence) { return influence.weight != 0.0F; });
            };
            // the slot's joint moves the points that no joint has weight on
            if (points.empty() || std::ranges::any_of(points, unweighted)) {
                joints.insert(rig.slots[settings.slot].joint);
            }
            for (const std::vector<Influence>& point : points) {
                for (const Influence& influence : point) {
                    joints.insert(influence.joint);
                }
            }
        }
    }
    for (const std::uint16_t joint : settings.joints) {
        joints.erase(joint);
    }
    return { joints.begin(), joints.end() };
}

curve::BasisCurve Path::curveOf(const std::vector<glm::vec2>& points, bool closed) {
    curve::BasisCurve shape{ .basis = curve::Basis::Bezier, .periodic = closed, .points = {} };
    constexpr std::size_t PER_POINT = 3;  // an in handle, the point and an out handle
    const std::size_t count = points.size();
    if (count < 2 * PER_POINT || count % PER_POINT != 0) {
        return shape;
    }
    // the curve starts on the first point, so the handle before it goes last when the curve is
    // closed, and an open curve has no use for either end's outer handle
    for (std::size_t index = 1; index < (closed ? count + 1 : count - 1); index++) {
        shape.points.emplace_back(points[index % count], 0.0F);
    }
    return shape;
}

std::vector<float> Path::measuredBy(const attachment::Path& path, std::size_t segments) {
    const bool usable = path.lengths.size() == segments && std::ranges::all_of(path.lengths, [](float length) { return std::isfinite(length) && length >= 0.0F; });
    if (path.constantSpeed || !usable || std::accumulate(path.lengths.begin(), path.lengths.end(), 0.0F) <= 0.0F) {
        return {};
    }
    return path.lengths;
}

void Path::solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const {
    if (settings_.slot >= subject.rig.slots.size() || settings_.slot >= pose->pose().slots.size()) {
        return;
    }
    const internal::Figure figure(subject.rig, *pose, subject.skin);
    const std::uint16_t stand = figure.slotJoint(settings_.slot);
    const std::optional<std::uint32_t> shown = figure.attachment(settings_.slot, pose->pose().slots[settings_.slot].attachment);
    const attachment::Path* path = shown.has_value() ? std::get_if<attachment::Path>(&subject.rig.attachments[*shown]) : nullptr;
    std::vector<glm::vec2> points;
    if (path == nullptr || !figure.shown(stand) || !figure.place(path->vertices, stand, nullptr, &points)) {
        return;
    }
    const curve::BasisCurve shape = curveOf(points, path->closed);
    if (shape.points.empty()) {
        return;
    }
    const curve::Measured measured(shape);
    if (!animation::internal::Laid::possible(measured)) {
        return;
    }
    // every joint is mixed from where it stood before the first of them moved
    std::vector<Pose::Joint> stood;
    std::vector<float> lengths;
    stood.reserve(settings_.joints.size());
    lengths.reserve(settings_.joints.size());
    for (const std::uint16_t joint : settings_.joints) {
        stood.push_back(internal::placeOf(*pose, joint, animation::constraint::Space::World));
        lengths.push_back(subject.rig.joints[joint].length * glm::length(glm::vec2(pose->world(joint)[0])));
    }
    const std::vector<float>& numbers = values.numbers;
    const animation::internal::Laid laid{ .layout = settings_.layout,
        .position = numbers[POSITION],
        .spacing = numbers[SPACING],
        .segments = measuredBy(*path, measured.segments()) };
    const std::vector<curve::Measured::Place> places = laid.places(measured, lengths);

    const glm::vec2 translation = glm::vec2(animation::internal::held(numbers[TRANSLATION]), animation::internal::held(numbers[TRANSLATION + 1])) *
        values.weight();
    const float rotation = animation::internal::held(numbers[ROTATION]) * values.weight();
    const float side = glm::determinant(glm::mat2(pose->world(stand))) < 0.0F ? -1.0F : 1.0F;
    const float offset = animation::internal::finiteOr(numbers[OFFSET], 0.0F) * side;
    for (std::size_t index = 0; index < stood.size(); index++) {
        Pose::Joint& place = stood[index];
        const glm::vec3& direction = places[index].direction;
        if (glm::dot(direction, direction) > 0.0F) {
            const float wanted = std::atan2(direction.y, direction.x) + offset;
            place.rotation += animation::internal::shortest(wanted - place.rotation) * rotation;
        }
        place.translation = glm::mix(place.translation, glm::vec2(places[index].position), translation);
        internal::put(place, settings_.joints[index], animation::constraint::Space::World, pose);
    }
}

};  // namespace v3d::animation::rig::constraint
