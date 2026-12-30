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
#include <vector>

#include <glm/vec2.hpp>

#include "Grid.h"
#include "Loop.h"
#include "Point.h"
#include "Segment.h"

namespace v3d::image::outline::internal {

/**
 * Takes points out of loops while every loop only grows, so what was inside one stays inside it.
 *
 * It makes two changes, the one that adds the least area first:
 *
 * - A point where the loop turns right, or does not turn, is taken out, and its neighbours joined.
 * - An edge between two left turns is taken out, and the edges beside it run on until they meet.
 *
 * A change is made only when the new edges stay in the image, stay within the tolerance of the loop
 * as it was walked, and touch no other edge of any loop.
 **/
class Simplifier final {
 public:
    /**
     * @param loops the loops, which touch neither themselves nor each other. The simplifier reads
     *              them until it is destroyed
     * @param size the image's size in pixels
     * @param tolerance how far a new edge may be from the loop, in pixels
     **/
    Simplifier(const std::vector<Loop>& loops, const glm::ivec2& size, float tolerance);

    /**
     * Make every change that can be made.
     **/
    void run();

    /**
     * The points of a loop as it now is, in order.
     * @param loop the index of the loop
     **/
    std::vector<Point> outline(std::size_t loop) const;

 private:
    /** A run of a loop's walked edges, each named by the corner it leaves. It may pass the end. **/
    struct Span {
        std::size_t first = 0;
        std::size_t count = 0;
    };

    /** A point of an outline, and the edge that leaves it. **/
    struct Vertex {
        Point at{};
        std::size_t loop = 0;
        std::size_t previous = 0;
        std::size_t next = 0;
        Span span{};            // the walked edges that the edge leaving it stands for
        bool alive = true;
    };

    /**
     * A change that could be made: the vertices from first to second are replaced by the corner, or
     * by nothing. first and second are one vertex when a point is taken out.
     **/
    struct Change {
        std::int64_t area = 0;  // twice the area it adds
        std::size_t before = 0;
        std::size_t first = 0;
        std::size_t second = 0;
        std::size_t after = 0;
        std::optional<Point> corner{};

        /** Orders changes by area, then by vertex so that the order never varies. **/
        bool operator>(const Change& other) const;
    };

    /** Queue the changes that start at a vertex. **/
    void propose(std::size_t vertex);

    /** Queue the change that takes out the edge that leaves a vertex, if its neighbours meet. **/
    void proposeCorner(std::size_t vertex);

    /**
     * Choose the point that takes the place of an edge: the one of least area, on a whole step,
     * from which no point of the old path is left outside.
     * @param change the change to fill in, whose vertices are set
     * @return whether there is one
     **/
    bool chooseCorner(Change* change) const;

    /** Whether no change made since it was queued has touched its vertices. **/
    bool current(const Change& change) const;

    /** Whether the area it adds holds no vertex, and its edges meet no other. **/
    bool clear(const Change& change) const;

    /** Whether its edges are within the tolerance of what they stand for. **/
    bool close(const Change& change) const;

    /** Whether each point of a line is within the tolerance of a run of walked edges. **/
    bool follows(const Segment& line, std::size_t loop, const Span& span) const;

    /**
     * How far a point is from a run of walked edges. It may answer with more than the least
     * distance, once it has found one of half the tolerance or less.
     * @param hint where in the run to look first, which is set to where the distance was found
     **/
    double distance(const glm::dvec2& point, std::size_t loop, const Span& span, std::size_t* hint) const;

    void apply(const Change& change);

    /** Join two vertices by an edge, and add it to the grid. **/
    void join(const Grid::Edge& edge, const Span& span);

    /** Two runs, the second starting in or at the end of the first, as one. **/
    Span merged(std::size_t loop, const std::array<std::size_t, 2>& vertices) const;

    std::reference_wrapper<const std::vector<Loop>> loops_;
    Point extent_;
    double tolerance_;                  // in steps, as every length here is
    std::vector<Vertex> vertices_;
    std::vector<std::size_t> starts_;   // a live vertex of each loop
    std::vector<std::size_t> counts_;   // how many vertices each loop has
    Grid grid_;
    std::priority_queue<Change, std::vector<Change>, std::greater<>> changes_;
};

};  // namespace v3d::image::outline::internal
