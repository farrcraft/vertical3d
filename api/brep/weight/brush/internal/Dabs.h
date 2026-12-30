/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/internal/Surface.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::brush::internal {

/**
 * A brush that is set down on a mesh again and again, and the greatest share it has given each
 * vertex.
 **/
class Dabs final {
 public:
    /**
     * @param shown the mesh as it is shown
     * @param world takes a point of the mesh to the space of the brush
     * @param brush the brush, which check() has passed
     * @param eye where the brush is seen from, or nothing for nowhere
     **/
    Dabs(const BRep& shown, const glm::mat4& world, const Brush& brush, const std::optional<Eye>& eye);

    /**
     * Set the brush down at the place on the surface nearest to a point, among the triangles that
     * face the eye. It reaches nothing when that is farther than its radius.
     **/
    void set(const glm::vec3& point);

    const weight::internal::Surface& surface() const noexcept;
    const Brush& brush() const noexcept;
    const std::vector<float>& shares() const noexcept;

 private:
    /**
     * Find the triangles that share each edge of each triangle.
     **/
    void join();

    /**
     * Find the triangles that face the eye.
     * @param mirrored whether the mesh is placed as its mirror image, which turns its triangles
     *        round
     **/
    void face(const Eye& eye, bool mirrored);

    /**
     * Give a vertex its share, where it is greater than the one it has.
     **/
    void give(std::size_t vertex, const glm::vec3& middle);

    /**
     * Reach the vertices the surface joins to a triangle within the radius.
     **/
    void follow(std::size_t triangle, const glm::vec3& middle);

    /**
     * @return how far a point is from the line between two vertices
     **/
    float distanceTo(std::size_t from, std::size_t to, const glm::vec3& point) const;

    weight::internal::Surface surface_;
    Brush brush_;
    std::vector<float> shares_;
    std::vector<bool> facing_;
    // the triangles by the edges they have, each edge's together, and where each triangle's three
    // edges are among them: the first entry and the one after the last
    std::vector<std::size_t> sharing_;
    std::vector<std::array<std::pair<std::size_t, std::size_t>, 3>> edges_;
    // the last time the brush was set down that crossed each triangle
    std::vector<std::uint32_t> crossed_;
    std::uint32_t count_ = 0;
    std::vector<std::size_t> open_;
};

};  // namespace v3d::brep::weight::brush::internal
