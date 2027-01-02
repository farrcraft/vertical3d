/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "Point.h"
#include "Segment.h"

namespace v3d::image::outline::internal {

/**
 * The edges of every outline, kept by the squares of the image they pass through. Those near a
 * place are found without reading them all. An edge that is replaced stays in the grid, and the
 * reader leaves it out.
 **/
class Grid final {
 public:
    /** An edge by the vertices it joins. **/
    struct Edge {
        std::size_t from = 0;
        std::size_t to = 0;
    };

    /**
     * An empty grid.
     * @param extent the bottom right corner of the image
     **/
    explicit Grid(const Point& extent);

    /**
     * Add an edge.
     * @param edge the vertices it joins
     * @param line where they are, inside the image
     **/
    void add(const Edge& edge, const Segment& line);

    /**
     * Every edge that passes near a rectangle, and at least all that meet it. An edge may be listed
     * more than once.
     * @param diagonal two opposite corners of the rectangle, inside the image
     **/
    std::vector<Edge> around(const Segment& diagonal) const;

 private:
    static constexpr std::int64_t SIDE = 16 * UNITS_PER_PIXEL;

    /** Where the square at a column and a row is kept. **/
    std::size_t index(const Point& square) const;

    std::int64_t columns_;
    std::vector<std::vector<Edge>> squares_;
};

};  // namespace v3d::image::outline::internal
