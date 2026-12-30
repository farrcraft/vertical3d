/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/animation/rig/PolygonClip.h>

#include <array>
#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::figure {

/**
 * What a clip leaves of a part, as triangles between points of the part's own triangles.
 *
 * Each point is held by its triangle's corners, so the cut stays on the part as the part moves.
 **/
struct Cut final {
    /**
     * A point on a triangle of the part.
     **/
    struct Point final {
        std::array<std::uint32_t, 3> corners{};     /**< points of the part **/
        glm::vec3 weights{ 1.0F, 0.0F, 0.0F };      /**< how much of each corner it is, which sum to 1 **/

        /**
         * The value at the point of something the part has at each of its points.
         **/
        template <typename T>
        T mix(const std::vector<T>& values) const {
            return (values[corners[0]] * weights.x) + (values[corners[1]] * weights.y) + (values[corners[2]] * weights.z);
        }
    };

    std::vector<Point> points{};
    std::vector<std::uint32_t> indices{};   /**< three a triangle, in the order of the part's **/

    /**
     * Cut a part to a clip, where both are now.
     *
     * @param clip one that holds a polygon
     **/
    static Cut of(const v3d::animation::rig::Part& part, const v3d::animation::rig::PolygonClip& clip);

    /**
     * The whole of a part, with its own points and triangles.
     **/
    static Cut whole(const v3d::animation::rig::Part& part);
};

};  // namespace v3d::editor::scene::figure
