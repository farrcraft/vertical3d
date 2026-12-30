/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::brep::flat::internal {

/**
 * Rows of points in even triangles over an area, from which those inside its outlines are taken.
 *
 * Neighbours are one spacing apart, along a row and between rows. The rows run along x, and one of
 * the points is at the middle of the area.
 **/
class Lattice final {
 public:
    /**
     * @param points the points of the area to cover, each finite. There is at least one
     * @param spacing how far apart neighbours are, above 0 and finite
     **/
    Lattice(std::span<const glm::vec2> points, float spacing);

    /**
     * Whether the lattice has a number of points a mesh can use, and a float holds each of them
     * closely enough. No other function may be called when it is not.
     **/
    bool usable() const noexcept;

    /**
     * Add a side of an outline. Points nearer to it than half the spacing are left out.
     **/
    void addSide(const glm::dvec2& from, const glm::dvec2& to);

    /**
     * Leave out the points nearer to a line than half the spacing.
     * @param from one end of the line
     * @param to the other end, which can be the same place
     **/
    void clear(const glm::dvec2& from, const glm::dvec2& to);

    /**
     * The points inside the outlines that were not left out, row by row. Each side of every outline
     * has to have been added. A point inside an odd number of outlines is inside.
     **/
    std::vector<glm::vec2> inside();

 private:
    /** Where the first point of a row is. **/
    glm::dvec2 rowStart(std::int64_t row) const;

    double spacing_;
    double rowHeight_;
    glm::dvec2 middle_;
    std::int64_t middleRow_ = 0;
    std::int64_t middleColumn_ = 0;
    std::int64_t rows_ = 0;
    std::int64_t columns_ = 0;
    bool usable_ = false;
    std::vector<std::uint8_t> left_;            // 1 for each point left out, row by row
    std::vector<std::vector<double>> sides_;    // the x of each side of an outline, where it crosses each row
};

};  // namespace v3d::brep::flat::internal
