/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cut.h"

#include <api/brep/Index.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <CDT.h>
#include <glm/vec2.hpp>

#include "Shape.h"
#include "internal/Inside.h"
#include "internal/Lattice.h"
#include "internal/Lines.h"

namespace v3d::brep::flat {

namespace {

using internal::Inside;
using internal::Lines;
using Triangulation = CDT::Triangulation<double>;

/** The parts each edge was cut into by the points on it. An edge in one part has no entry. **/
using Parts = CDT::unordered_map<CDT::Edge, CDT::EdgeVec>;

std::unexpected<v3d::type::Failure> refuse(std::string_view reason) {
    return v3d::type::fail(std::format("Could not cut the shape: {}", reason));
}

/** What a refusal calls a point. **/
std::size_t called(const Shape& shape, std::size_t point) {
    return point < shape.names.size() ? shape.names[point] : point;
}

/**
 * Check what the triangulation cannot: that every number is finite, and every place names a point.
 **/
std::expected<void, v3d::type::Failure> checkPlaces(const Shape& shape) {
    const auto bad = std::ranges::find_if(shape.points, [](const glm::vec2& point) { return !std::isfinite(point.x) || !std::isfinite(point.y); });
    if (bad != shape.points.end()) {
        return refuse(std::format("point {} is not finite", called(shape, static_cast<std::size_t>(bad - shape.points.begin()))));
    }
    for (const std::array<Index, 2>& edge : shape.edges) {
        if (std::max(edge[0], edge[1]) >= shape.points.size()) {
            return refuse(std::format("an edge names point {}, and there are {} points", std::max(edge[0], edge[1]), shape.points.size()));
        }
        if (edge[0] == edge[1]) {
            return refuse(std::format("both ends of an edge are point {}", called(shape, edge[0])));
        }
    }
    return {};
}

/**
 * The sides and the edges of a shape, or why its outlines are not loops of their own points.
 **/
std::expected<Lines, v3d::type::Failure> linesOf(const Shape& shape) {
    if (shape.outlines.empty()) {
        return refuse("it has no outline");
    }
    Lines lines;
    lines.onOutline.resize(shape.points.size(), 0);
    for (const std::vector<Index>& outline : shape.outlines) {
        if (outline.size() < 3) {
            return refuse(std::format("an outline has {} points, expected 3 or more", outline.size()));
        }
        Index before = outline.back();
        for (const Index point : outline) {
            if (point >= shape.points.size()) {
                return refuse(std::format("an outline names point {}, and there are {} points", point, shape.points.size()));
            }
            if (lines.onOutline[point] != 0) {
                return refuse(std::format("the outlines pass through point {} twice", called(shape, point)));
            }
            lines.onOutline[point] = 1;
            lines.sides.emplace_back(before, point);
            before = point;
        }
    }
    for (const std::array<Index, 2>& edge : shape.edges) {
        lines.fixed.emplace_back(edge[0], edge[1]);
    }
    return lines;
}

/**
 * The points to add inside a shape, a spacing apart.
 **/
std::expected<std::vector<glm::vec2>, v3d::type::Failure> spaced(const Shape& shape, const Lines& lines, float spacing) {
    const bool inRange = spacing > 0.0F && std::isfinite(spacing);
    if (!inRange) {
        return refuse(std::format("the spacing is {}, expected more than 0", spacing));
    }
    internal::Lattice lattice(shape.points, spacing);
    if (!lattice.usable()) {
        return refuse(std::format("the spacing {} is too small for its size", spacing));
    }
    for (const CDT::Edge& side : lines.sides) {
        lattice.addSide(shape.points[side.v1()], shape.points[side.v2()]);
    }
    for (const CDT::Edge& edge : lines.fixed) {
        lattice.clear(shape.points[edge.v1()], shape.points[edge.v2()]);
    }
    for (const glm::vec2& point : shape.points) {
        lattice.clear(point, point);
    }
    return lattice.inside();
}

/** An edge as a message names it. **/
std::string named(const Shape& shape, const Lines& lines, const CDT::Edge& edge) {
    const bool isSide = std::ranges::find(lines.sides, edge) != lines.sides.end();
    return std::format("the {} from point {} to {}", isSide ? "side" : "edge", called(shape, edge.v1()), called(shape, edge.v2()));
}

/**
 * Triangulate points over their whole hull, with each side and each edge kept as sides of the
 * triangles.
 **/
std::expected<Triangulation, v3d::type::Failure> triangulated(const Shape& shape, const std::vector<glm::vec2>& points, const Lines& lines) {
    std::vector<CDT::V2d<double>> vertices;
    vertices.reserve(points.size());
    for (const glm::vec2& point : points) {
        vertices.emplace_back(point.x, point.y);
    }
    try {
        Triangulation triangulation(CDT::VertexInsertionOrder::Auto, CDT::IntersectingConstraintEdges::NotAllowed, 0.0);
        triangulation.insertVertices(vertices);
        triangulation.insertEdges(lines.sides);
        triangulation.insertEdges(lines.fixed);
        triangulation.eraseSuperTriangle();
        return triangulation;
    } catch (const CDT::DuplicateVertexError& error) {
        const auto [first, second] = std::minmax({called(shape, error.v1()), called(shape, error.v2())});
        return refuse(std::format("points {} and {} are in the same place", first, second));
    } catch (const CDT::IntersectingConstraintsError& error) {
        return refuse(std::format("{} crosses {}", named(shape, lines, error.e1()), named(shape, lines, error.e2())));
    } catch (const CDT::Error& error) {
        return refuse(error.description());
    }
}

/** The parts of an edge, which is the edge itself when no point is on it. **/
CDT::EdgeVec partsOf(const Parts& parts, const CDT::Edge& edge) {
    const auto found = parts.find(edge);
    return found == parts.end() ? CDT::EdgeVec{edge} : found->second;
}

/**
 * The parts of every side, or why the outlines touch. A point of an outline that is on a side it is
 * not an end of is where they do.
 **/
std::expected<CDT::EdgeUSet, v3d::type::Failure> boundaryOf(const Shape& shape, const Lines& lines, const Parts& parts) {
    CDT::EdgeUSet boundary;
    for (const CDT::Edge& side : lines.sides) {
        for (const CDT::Edge& part : partsOf(parts, side)) {
            for (const CDT::VertInd end : {part.v1(), part.v2()}) {
                const bool isEnd = end == side.v1() || end == side.v2();
                // an added point is never on a side
                if (!isEnd && lines.onOutline[end] != 0) {
                    return refuse(std::format("the outlines touch at point {}", called(shape, end)));
                }
            }
            boundary.insert(part);
        }
    }
    return boundary;
}

/** The side of a triangle that a neighbour is across. **/
CDT::Edge sideOf(const CDT::Triangle& triangle, std::size_t side) {
    return {triangle.vertices[side], triangle.vertices[(side + 1) % triangle.vertices.size()]};
}

/**
 * Which triangles are inside the outlines, 1 for each that is.
 *
 * What is beyond the hull is outside, and crossing a part of an outline goes from outside to inside
 * or back.
 **/
std::vector<std::uint8_t> insideOf(const CDT::TriangleVec& triangles, const CDT::EdgeUSet& boundary) {
    std::vector<std::uint8_t> inside(triangles.size(), 0);
    std::vector<std::uint8_t> reached(triangles.size(), 0);
    std::vector<CDT::TriInd> open;
    const auto reach = [&](CDT::TriInd triangle, bool isInside) {
        if (reached[triangle] == 0) {
            reached[triangle] = 1;
            inside[triangle] = isInside ? 1 : 0;
            open.push_back(triangle);
        }
    };
    for (CDT::TriInd index = 0; index < triangles.size(); ++index) {
        const CDT::Triangle& triangle = triangles[index];
        for (std::size_t side = 0; side < triangle.neighbors.size(); ++side) {
            if (triangle.neighbors[side] == CDT::noNeighbor) {
                reach(index, boundary.contains(sideOf(triangle, side)));
            }
        }
    }
    while (!open.empty()) {
        const CDT::TriInd from = open.back();
        open.pop_back();
        const CDT::Triangle& triangle = triangles[from];
        for (std::size_t side = 0; side < triangle.neighbors.size(); ++side) {
            if (triangle.neighbors[side] != CDT::noNeighbor) {
                reach(triangle.neighbors[side], (inside[from] != 0) != boundary.contains(sideOf(triangle, side)));
            }
        }
    }
    return inside;
}

/** What of a triangulation is inside a boundary. **/
Inside insideOf(const Triangulation& triangulation, const CDT::EdgeUSet& boundary) {
    Inside result;
    result.points.resize(triangulation.vertices.size(), 0);
    const std::vector<std::uint8_t> inside = insideOf(triangulation.triangles, boundary);
    for (std::size_t index = 0; index < inside.size(); ++index) {
        if (inside[index] == 0) {
            continue;
        }
        const CDT::Triangle& triangle = triangulation.triangles[index];
        result.triangles.push_back({triangle.vertices[0], triangle.vertices[1], triangle.vertices[2]});
        for (std::size_t side = 0; side < triangle.vertices.size(); ++side) {
            result.points[triangle.vertices[side]] = 1;
            result.edges.insert(sideOf(triangle, side));
        }
    }
    return result;
}

/**
 * The parts of every fixed edge in order, each once, or which edge has a part outside the outlines.
 **/
std::expected<std::vector<std::array<Index, 2>>, v3d::type::Failure> fixedInside(const Shape& shape, const Lines& lines, const Parts& parts,
    const Inside& inside) {
    CDT::EdgeVec found;
    for (const CDT::Edge& edge : lines.fixed) {
        for (const CDT::Edge& part : partsOf(parts, edge)) {
            if (!inside.edges.contains(part)) {
                return refuse(std::format("{} leaves the outlines", named(shape, lines, edge)));
            }
            found.push_back(part);
        }
    }
    std::ranges::sort(found, [](const CDT::Edge& left, const CDT::Edge& right) { return left < right; });
    const auto repeats = std::ranges::unique(found);
    found.erase(repeats.begin(), repeats.end());
    std::vector<std::array<Index, 2>> edges;
    edges.reserve(found.size());
    for (const CDT::Edge& edge : found) {
        edges.push_back({edge.v1(), edge.v2()});
    }
    return edges;
}

};  // namespace

/**
 **/
std::expected<Cut, v3d::type::Failure> cut(const Shape& shape, std::optional<float> spacing) {
    if (const std::expected<void, v3d::type::Failure> places = checkPlaces(shape); !places) {
        return std::unexpected(places.error());
    }
    const std::expected<Lines, v3d::type::Failure> lines = linesOf(shape);
    if (!lines) {
        return std::unexpected(lines.error());
    }
    Cut result;
    result.points = shape.points;
    if (spacing) {
        const std::expected<std::vector<glm::vec2>, v3d::type::Failure> added = spaced(shape, *lines, *spacing);
        if (!added) {
            return std::unexpected(added.error());
        }
        result.points.insert(result.points.end(), added->begin(), added->end());
    }

    const std::expected<Triangulation, v3d::type::Failure> triangulation = triangulated(shape, result.points, *lines);
    if (!triangulation) {
        return std::unexpected(triangulation.error());
    }
    const Parts parts = CDT::EdgeToPiecesMapping(triangulation->pieceToOriginals);
    const std::expected<CDT::EdgeUSet, v3d::type::Failure> boundary = boundaryOf(shape, *lines, parts);
    if (!boundary) {
        return std::unexpected(boundary.error());
    }

    Inside inside = insideOf(*triangulation, *boundary);
    const auto outside = std::ranges::find(inside.points, std::uint8_t{0});
    if (outside != inside.points.end()) {
        return refuse(std::format("point {} is outside the outlines", called(shape, static_cast<std::size_t>(outside - inside.points.begin()))));
    }
    std::expected<std::vector<std::array<Index, 2>>, v3d::type::Failure> edges = fixedInside(shape, *lines, parts, inside);
    if (!edges) {
        return std::unexpected(edges.error());
    }
    result.triangles = std::move(inside.triangles);
    result.edges = std::move(*edges);
    return result;
}

};  // namespace v3d::brep::flat
