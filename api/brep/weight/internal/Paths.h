/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <queue>
#include <utility>
#include <vector>

#include "Cells.h"

#include <glm/vec3.hpp>

namespace v3d::brep::weight::internal {

/**
 * The shortest ways from one joint's bones through the cells in a mesh, as paths of straight lines.
 *
 * A path leaves a bone, turns at the centres of cells, and stays in the mesh's cells. The search is
 * Lazy Theta*: a cell takes the turning point of the cell that reached it, and the line to that
 * point is checked only when the cell's own turn comes.
 *
 * Every place and distance is in the space of the cells.
 **/
class Paths final {
 public:
    using Segment = std::array<glm::dvec3, 2>;

    /**
     * @param cells the mesh's cells, which outlive the paths
     **/
    explicit Paths(const Cells* cells);

    /**
     * Find the paths from the bones of a joint. Those of the last joint are lost.
     *
     * @return whether any part of a bone is in the mesh
     **/
    bool from(const std::vector<Segment>& bones);

    /**
     * @return how far a place is from the nearest of the bones, or nothing when no path reaches it
     **/
    std::optional<double> to(const glm::dvec3& place) const;

 private:
    using Entry = std::pair<float, std::uint32_t>;

    /**
     * A step to one of the cells round another.
     **/
    struct Step {
        std::int32_t offset;
        glm::dvec3 way;
        float length;
    };

    /**
     * Added to the place of a bone, to tell it from that of a cell.
     **/
    static constexpr std::uint32_t BONE = 1U << 31U;

    /**
     * @return the place nearest to a point on a bone
     **/
    static glm::dvec3 nearest(const Segment& bone, const glm::dvec3& place);

    /**
     * @return where a path to a place turns last, given the cell or the bone it comes from
     **/
    glm::dvec3 turn(std::uint32_t source, const glm::dvec3& place) const;

    /**
     * @return how far a place is along the path that comes from a cell or a bone
     **/
    float through(std::uint32_t source, const glm::dvec3& place) const;

    /**
     * Give a cell the way through a source, where it is shorter than the one it has.
     *
     * @param distance how far the cell is along that way
     **/
    void offer(std::uint32_t cell, std::uint32_t source, float distance);

    const Cells* cells_;
    std::vector<Step> steps_;
    std::vector<Segment> bones_;
    // for each cell, how far it is, what it is reached from, and whether its way is settled
    std::vector<float> distances_;
    std::vector<std::uint32_t> sources_;
    std::vector<std::uint8_t> settled_;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> waiting_;
};

};  // namespace v3d::brep::weight::internal
