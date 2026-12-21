/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::render::realtime::canvas {

/**
 * A polygon that triangles are cut against, keeping what lies inside it or what lies outside.
 *
 * A concave polygon is cut into triangles and the triangles are merged into convex pieces, so
 * each triangle is cut against convex shapes only. The pieces cover the polygon once, so what a
 * triangle keeps inside one piece never overlaps what it keeps inside another.
 *
 * A cut does not see what a triangle carries. It gives each kept corner as weights over the
 * triangle's three corners, and the caller blends whatever its corners hold by them.
 **/
class PolygonClip final {
 public:
    /**
     * Which side of the polygon a cut keeps.
     **/
    enum class Keep : uint8_t {
        Inside,
        Outside
    };

    /**
     * Weights over a triangle's three corners. They sum to 1.
     **/
    typedef glm::vec3 Weights;

    /**
     * Take a polygon to cut against.
     *
     * @param polygon the corners in order around its edge, either way round
     * @param keep which side of it a cut keeps
     * @return false, keeping no polygon, when it has fewer than three corners, no area, or edges
     *         that cross or touch other than at the corner they share
     **/
    bool set(std::span<const glm::vec2> polygon, Keep keep);

    /**
     * Drop the polygon.
     **/
    void reset() noexcept;

    /**
     * @return whether a polygon is held
     **/
    bool active() const noexcept;

    /**
     * @return the convex pieces the polygon was cut into, each counter clockwise
     **/
    const std::vector<std::vector<glm::vec2>>& pieces() const noexcept;

    /**
     * Cut a triangle, in the polygon's space.
     *
     * @param triangle the triangle's corners, either way round
     * @param kept filled with what the cut keeps, as convex polygons of weights over the
     *        triangle's corners, each in the triangle's winding. Cleared first
     **/
    void cut(const std::array<glm::vec2, 3>& triangle, std::vector<std::vector<Weights>>* kept) const;

 private:
    /**
     * A corner of a polygon being cut: where it is, and its weights over the triangle it came from.
     **/
    struct Cutting {
        glm::vec2 at;
        Weights weights;
    };

    /**
     * Keep the part of a polygon on one side of the line through an edge. A polygon that only
     * touches the line keeps nothing there.
     *
     * @param left true to keep what lies left of the edge, or on it, and false for what lies right
     **/
    static std::vector<Cutting> side(const std::vector<Cutting>& polygon, const glm::vec2& from, const glm::vec2& to, bool left);

    /**
     * @return the weights of a polygon's corners
     **/
    static std::vector<Weights> weights(const std::vector<Cutting>& polygon);

    std::vector<std::vector<glm::vec2>> pieces_;
    Keep keep_ = Keep::Inside;
};

};  // namespace v3d::render::realtime::canvas
