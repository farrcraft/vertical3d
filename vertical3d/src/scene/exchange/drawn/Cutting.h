/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::drawn {

/**
 * What a clip leaves of each triangle of a part at one frame, to be compared with another frame.
 **/
struct Cutting final {
    enum class State : std::uint8_t {
        Flat,   /**< too flat to be cut, as when its joint is scaled to nothing **/
        None,
        Some,
        Whole
    };

    struct Triangle final {
        std::array<glm::vec2, 3> corners{};
        State state = State::Whole;
        std::vector<std::vector<v3d::animation::rig::PolygonClip::Weights>> kept{};
    };

    std::vector<Triangle> triangles{};
    std::vector<glm::vec2> polygon{};   /**< the clip's corners **/

    /**
     * @param clip the clip of that polygon, or one that holds none, which leaves every triangle
     * whole
     * @param extent how far the figure's parts reach, which what is too flat is measured against
     **/
    static Cutting of(const v3d::animation::rig::Part& part, const std::vector<glm::vec2>& polygon, const v3d::animation::rig::PolygonClip& clip, float extent);

    /**
     * @return whether a triangle is in a state
     **/
    bool holds(State state) const;

    /**
     * Whether the part is cut as it is at another frame. The cut of a triangle is the same when its
     * corners are the same shares of the triangle's, or when the clip has moved with the triangle.
     * A triangle that is flat at either frame is not compared.
     *
     * @param extent how far the figure's parts reach
     **/
    bool same(const Cutting& other, float extent) const;

 private:
    /**
     * Whether a clip has moved with a triangle, so that it cuts it as it did.
     **/
    bool follows(std::size_t triangle, const Cutting& other, float extent) const;
};

};  // namespace v3d::editor::scene::exchange::drawn
