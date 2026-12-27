/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <glm/ext/vector_int3.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::internal {

/**
 * A grid of cubic cells round a mesh, which holds which of them are in the mesh.
 *
 * Every place it takes or gives is in the grid's own space, where a cell is one unit wide and
 * toGrid() takes a place of the mesh. The outermost layer of cells is never in the mesh, so a step
 * from a cell that is in the mesh stays on the grid.
 **/
class Cells final {
 public:
    using Triangle = std::array<Index, 3>;

    /**
     * The place of no cell.
     **/
    static constexpr std::uint32_t NONE = std::numeric_limits<std::uint32_t>::max();

    /**
     * @param points the mesh's points, each finite and not all in one place
     * @param triangles the mesh's faces, as places in points
     * @param resolution how many cells there are along the mesh's longest side
     **/
    Cells(const std::vector<glm::vec3>& points, const std::vector<Triangle>& triangles, std::uint32_t resolution);

    /**
     * @return a place of the mesh's space in the grid's
     **/
    glm::dvec3 toGrid(const glm::vec3& point) const;

    /**
     * @return how many cells the grid has, in the mesh or not
     **/
    std::size_t count() const noexcept;

    /**
     * @return how far apart two cells are in the array, for a step of one along each axis
     **/
    const glm::ivec3& strides() const noexcept;

    /**
     * @return whether the mesh's faces enclose any cell, which those of a flat mesh do not
     **/
    bool hasInside() const noexcept;

    /**
     * @return whether a cell is in the mesh: a face passes through it, or the faces enclose it
     **/
    bool inMesh(std::uint32_t cell) const {
        return solid_[cell] != 0;
    }

    glm::dvec3 centre(std::uint32_t cell) const;

    /**
     * @return the cell a place is in, or NONE when that cell is not in the mesh
     **/
    std::uint32_t at(const glm::dvec3& place) const;

    /**
     * @return whether the straight line from a cell's centre to a place stays in the mesh's cells.
     *         A line through the corner or the edge where two cells meet passes between them
     **/
    bool clear(std::uint32_t cell, const glm::dvec3& place) const;

    /**
     * @return the cells of the mesh that a straight line passes through, from its start to its end
     **/
    std::vector<std::uint32_t> along(const glm::dvec3& start, const glm::dvec3& end) const;

 private:
    using Corners = std::array<glm::dvec3, 3>;

    static constexpr glm::length_t AXES = 3;

    /**
     * One place where a line of cell centres passes through a triangle.
     **/
    struct Crossing {
        // the line, by the place of its first cell
        std::uint32_t line;
        // which way the triangle faces along the line, 1 or -1
        int way;
        double depth;
    };

    /**
     * How near two values are that count as equal, in cells.
     **/
    static constexpr double TIE = 1.0e-9;

    /**
     * How far beyond its sides a cell reaches when it is tested against a triangle, in cells.
     **/
    static constexpr double REACH = 1.0e-6;

    /**
     * How many of the three axes have to enclose a cell's centre for the cell to be inside.
     **/
    static constexpr int ENCLOSING = 2;

    std::uint32_t cellOf(const glm::ivec3& cell) const;
    bool onGrid(const glm::ivec3& cell) const;

    /**
     * The first and the last cell along one axis that a span of places can touch, within the layer
     * round the grid.
     **/
    std::array<int, 2> span(double low, double high, glm::length_t axis) const;

    /**
     * Put every cell a triangle passes through in the mesh.
     **/
    void cover(const Corners& corners);

    /**
     * @return whether a triangle touches a cell, given its corners from the cell's centre
     **/
    static bool touches(const Corners& corners);

    /**
     * Add where the lines of cell centres along an axis pass through a triangle.
     **/
    void cross(const Corners& corners, glm::length_t axis, std::vector<Crossing>* crossings) const;

    /**
     * Count one vote for each cell whose centre the triangles enclose along an axis. They do when
     * the triangles passed on the way to it, from each end, do not face as many times one way as
     * the other.
     **/
    void enclose(std::vector<Crossing>* crossings, glm::length_t axis, std::vector<std::uint8_t>* votes) const;

    /**
     * Visit the cells a straight line passes through, in order, until one is refused.
     *
     * @param visit takes a cell on or off the grid, and returns whether to go on
     * @return whether no cell was refused
     **/
    template <typename Visit>
    static bool walk(const glm::dvec3& from, const glm::dvec3& to, const Visit& visit);

    glm::dvec3 middle_{ 0.0 };
    double width_ = 1.0;
    glm::ivec3 size_{ 0 };
    glm::ivec3 strides_{ 0 };
    bool hasInside_ = false;
    std::vector<std::uint8_t> solid_;
};

};  // namespace v3d::brep::weight::internal
