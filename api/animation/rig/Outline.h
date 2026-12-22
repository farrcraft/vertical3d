/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Rig.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::animation::rig {

struct Pose;
class Solved;

/**
 * Where a slot's bounding box, point or path is, for a game to test hits against or place an
 * effect at.
 **/
struct Outline final {
    std::vector<glm::vec2> positions;  /**< in the rig's space: a polygon, one point, or a path's control points **/
    float rotation{ 0.0F };            /**< a point's direction, in radians **/
};

/**
 * @return the outline of what a slot shows, or none when it shows nothing, shows something
 *         other than a bounding box, point or path, or stands on a joint the skin leaves out
 **/
std::optional<Outline> outline(const Rig& rig, const Pose& pose, std::size_t skin, std::uint16_t slot);

/**
 * The outline of what a slot shows, with the joints where the figure's constraints put them.
 *
 * @param rig the slots and attachments
 * @param pose what each slot shows
 * @param solved the joints, from solve() with the same rig, pose and skin
 * @param skin an index into the rig's skins
 * @param slot an index into the rig's slots
 * @return as the form above
 * @throw std::invalid_argument for a solved pose with another number of joints than the rig
 **/
std::optional<Outline> outline(const Rig& rig, const Pose& pose, const Solved& solved, std::size_t skin, std::uint16_t slot);

};  // namespace v3d::animation::rig
