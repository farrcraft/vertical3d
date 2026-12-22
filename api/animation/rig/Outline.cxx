/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Outline.h"

#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/BoundingBox.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/animation/rig/internal/Figure.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>

#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig {

namespace {

std::optional<Outline> traced(const Rig& rig, const Pose& pose, const internal::Figure& figure, std::uint16_t slot) {
    if (slot >= rig.slots.size() || slot >= pose.slots.size()) {
        return std::nullopt;
    }
    const std::uint16_t joint = rig.slots[slot].joint;
    const std::optional<std::uint32_t> shown = figure.attachment(slot, pose.slots[slot].attachment);
    if (!shown || !figure.shown(joint)) {
        return std::nullopt;
    }
    const Attachment& shape = rig.attachments[*shown];
    Outline result;
    if (const attachment::Point* point = std::get_if<attachment::Point>(&shape)) {
        const glm::mat3& at = figure.joint(joint);
        result.positions.emplace_back(at * glm::vec3(point->translation, 1.0F));
        const glm::vec2 direction = glm::mat2(at) * glm::vec2(std::cos(point->rotation), std::sin(point->rotation));
        result.rotation = std::atan2(direction.y, direction.x);
        return result;
    }
    const attachment::Vertices* vertices = nullptr;
    if (const attachment::BoundingBox* box = std::get_if<attachment::BoundingBox>(&shape)) {
        vertices = &box->vertices;
    } else if (const attachment::Path* path = std::get_if<attachment::Path>(&shape)) {
        vertices = &path->vertices;
    }
    if (vertices == nullptr || !figure.place(*vertices, joint, nullptr, &result.positions)) {
        return std::nullopt;
    }
    return result;
}

};  // namespace

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the skin then the slot, as in parts()
std::optional<Outline> outline(const Rig& rig, const Pose& pose, std::size_t skin, std::uint16_t slot) {
    return traced(rig, pose, internal::Figure(rig, pose, skin), slot);
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the skin then the slot, as in parts()
std::optional<Outline> outline(const Rig& rig, const Pose& pose, const Solved& solved, std::size_t skin, std::uint16_t slot) {
    return traced(rig, pose, internal::Figure(rig, solved, skin), slot);
}

};  // namespace v3d::animation::rig
