/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>

#include <optional>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::drawn {

/**
 * Points of a plane that a turn, a scale and a move carry, at each of some frames.
 *
 * Two turns with their scales give one matrix, half a turn apart with both scales reversed. Each
 * frame has the one nearer to the frame before it, so what plays between two frames does not turn
 * over.
 **/
struct Placements final {
    std::vector<v3d::type::Transform> each{};   /**< one for each frame, in the plane at z = 0 **/
    std::vector<glm::vec2> points{};            /**< in the space the placements put in the plane **/

    /**
     * Find the placements of points that follow a joint.
     *
     * @param joint the joint at each frame
     * @param places the points at each frame
     * @param tolerance how far from its place a point can come
     * @return nothing when a point comes further than that, as with a joint that is sheared
     **/
    static std::optional<Placements> of(const std::vector<glm::mat3>& joint, const std::vector<std::vector<glm::vec2>>& places, float tolerance);
};

};  // namespace v3d::editor::scene::exchange::drawn
