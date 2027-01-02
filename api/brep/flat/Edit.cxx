/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Edit.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Surface.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <expected>
#include <format>
#include <numeric>
#include <optional>
#include <unordered_set>
#include <vector>

#include "Chart.h"
#include "Cut.h"
#include "Move.h"
#include "Recut.h"
#include "Shape.h"
#include "internal/Sheet.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::flat {

namespace {

using internal::Sheet;
using Checked = std::expected<void, v3d::type::Failure>;
using Edited = std::expected<Recut, v3d::type::Failure>;

/**
 * What an edit did that kept the triangles of a mesh.
 **/
Recut uncut(const BRep& mesh) {
    Recut result;
    result.points.resize(mesh.vertexCount());
    std::iota(result.points.begin(), result.points.end(), Index{ 0 });
    return result;
}

/**
 * Cut a sheet, and rebuild the mesh it is of from the cut.
 **/
Edited recut(BRep* mesh, const Sheet& sheet) {
    return sheet.cut().and_then([&](const Cut& made) { return sheet.rebuild(mesh, made); });
}

/**
 * Mark numbered edges as fixed. The attribute is made when the mesh has none.
 **/
Checked mark(BRep* mesh, const std::vector<Index>& edges) {
    const auto layer = mesh->attributes().add(FIXED, Domain::Edge, Type::Bool, mesh->fullEdgeCount());
    if (!layer) {
        return std::unexpected(layer.error());
    }
    std::vector<bool>& marks = *mesh->attributes().values<bool>(FIXED);
    for (const Index edge : edges) {
        marks[edge] = true;
    }
    mesh->touch();
    return {};
}

/**
 * The numbered edges of a mesh a cut's fixed edges are, or nothing when it does not have them all.
 **/
std::optional<std::vector<Index>> held(const Sheet& sheet, const Cut& made) {
    const std::vector<Index> standing = sheet.standing();
    std::vector<Index> edges;
    for (const std::array<Index, 2>& ends : made.edges) {
        const std::optional<Index> edge = sheet.edgeBetween(standing[ends[0]], standing[ends[1]]);
        if (!edge) {
            return std::nullopt;
        }
        edges.push_back(*edge);
    }
    return edges;
}

/**
 * Give every corner at some points a UV, one for each point.
 **/
void show(BRep* mesh, const std::vector<Index>& points, const std::vector<glm::vec2>& uvs) {
    std::vector<std::optional<glm::vec2>> given(mesh->vertexCount());
    for (std::size_t each = 0; each < points.size(); ++each) {
        given[points[each]] = uvs[each];
    }
    std::vector<glm::vec2>& values = *mesh->attributes().values<glm::vec2>(Attributes::UV);
    for (Index half = 0; half < mesh->edgeCount(); ++half) {
        if (const std::optional<glm::vec2>& uv = given[mesh->edge(half)->vertex()]) {
            values[half] = *uv;
        }
    }
    mesh->touch();
}

};  // namespace

/**
 **/
Edited addPoints(BRep& mesh, const std::vector<glm::vec2>& places) {
    std::expected<Sheet, v3d::type::Failure> sheet = Sheet::of(mesh);
    if (!sheet) {
        return std::unexpected(sheet.error());
    }
    if (places.empty()) {
        return uncut(mesh);
    }
    const Surface surface(mesh);
    for (const glm::vec2& place : places) {
        sheet->add(place, surface.nearest(glm::vec3(place, 0.0F)));
    }
    Edited made = recut(&mesh, *sheet);
    if (!made) {
        const auto outside = std::ranges::find_if(places, [&](const glm::vec2& place) { return !sheet->covers(place); });
        if (outside != places.end()) {
            return Sheet::refuse(std::format("({}, {}) is outside it", outside->x, outside->y));
        }
    }
    return made;
}

/**
 **/
Edited addPointOnEdge(BRep& mesh, const std::array<Index, 2>& ends, float share) {
    std::expected<Sheet, v3d::type::Failure> sheet = Sheet::of(mesh);
    if (!sheet) {
        return std::unexpected(sheet.error());
    }
    if (!sheet->edgeBetween(ends[0], ends[1])) {
        return Sheet::refuse(std::format("no edge joins points {} and {}", ends[0], ends[1]));
    }
    const bool between = share > 0.0F && share < 1.0F;
    if (!between) {
        return Sheet::refuse(std::format("the share along the edge is {}, expected between 0 and 1", share));
    }
    sheet->addOn(ends, share);
    return recut(&mesh, *sheet);
}

/**
 **/
Edited movePoints(BRep& mesh, const std::vector<Move>& moves) {
    std::expected<Sheet, v3d::type::Failure> sheet = Sheet::of(mesh);
    if (!sheet) {
        return std::unexpected(sheet.error());
    }
    BRep moved(mesh);
    std::unordered_set<Index> named;
    bool anyMoved = false;
    for (const Move& move : moves) {
        if (const Checked there = sheet->has(move.point); !there) {
            return std::unexpected(there.error());
        }
        if (!named.insert(move.point).second) {
            return Sheet::refuse(std::format("point {} is moved twice", move.point));
        }
        const glm::vec3 to(move.to, 0.0F);
        anyMoved = anyMoved || moved.vertex(move.point)->point() != to;
        sheet->move(move.point, move.to);
        moved.vertex(move.point)->point(to);
    }
    if (!anyMoved) {
        return uncut(mesh);
    }
    // the triangles can all face one way and still overlap, which only a cut finds
    const std::expected<Cut, v3d::type::Failure> made = sheet->cut();
    if (!made) {
        return std::unexpected(made.error());
    }
    if (!Sheet::facing(moved, false)) {
        return sheet->rebuild(&mesh, *made);
    }
    for (const Move& move : moves) {
        mesh.vertex(move.point)->point(glm::vec3(move.to, 0.0F));
    }
    for (Index face = 0; face < mesh.faceCount(); ++face) {
        mesh.face(face)->normal(newellNormal(mesh, face));
    }
    mesh.touch();
    return uncut(mesh);
}

/**
 **/
Edited slidePoints(BRep& mesh, const std::vector<Move>& moves) {
    const std::expected<Chart, v3d::type::Failure> chart = Chart::of(mesh);
    if (!chart) {
        return Sheet::refuse(chart.error().reason);
    }
    std::vector<Index> points;
    std::vector<glm::vec2> uvs;
    for (const Move& move : moves) {
        // a point that stays keeps the UV it has, which the chart would round
        if (move.point < mesh.vertexCount() && glm::vec2(mesh.vertex(move.point)->point()) != move.to) {
            points.push_back(move.point);
            uvs.push_back(chart->uvAt(move.to));
        }
    }
    return movePoints(mesh, moves).transform([&](const Recut& made) {
        if (!points.empty()) {
            for (Index& point : points) {
                point = made.points[point];
            }
            show(&mesh, points, uvs);
        }
        return made;
    });
}

/**
 **/
Edited replaceOutlines(BRep& mesh, const std::vector<std::vector<glm::vec2>>& outlines, std::optional<float> spacing) {
    const std::expected<Chart, v3d::type::Failure> chart = Chart::of(mesh);
    if (!chart) {
        return Sheet::refuse(chart.error().reason);
    }
    std::expected<Sheet, v3d::type::Failure> sheet = Sheet::of(mesh);
    if (!sheet) {
        return std::unexpected(sheet.error());
    }
    const std::expected<Cut, v3d::type::Failure> made = cut(Shape::of(outlines), spacing);
    if (!made) {
        return std::unexpected(made.error());
    }
    std::size_t released = 0;
    for (Index point = 0; point < mesh.vertexCount(); ++point) {
        released += sheet->remove(point);
    }
    const Surface surface(mesh);
    std::vector<glm::vec2> uvs;
    uvs.reserve(made->points.size());
    for (const glm::vec2& point : made->points) {
        sheet->add(point, surface.nearest(glm::vec3(point, 0.0F)));
        uvs.push_back(chart->uvAt(point));
    }
    return sheet->rebuild(&mesh, *made).transform([&](Recut replaced) {
        replaced.released = released;
        show(&mesh, replaced.added, uvs);
        return replaced;
    });
}

/**
 **/
Edited removePoints(BRep& mesh, const std::vector<Index>& points) {
    std::expected<Sheet, v3d::type::Failure> sheet = Sheet::of(mesh);
    if (!sheet) {
        return std::unexpected(sheet.error());
    }
    std::size_t released = 0;
    for (const Index point : points) {
        if (const Checked there = sheet->has(point); !there) {
            return std::unexpected(there.error());
        }
        released += sheet->remove(point);
    }
    if (points.empty()) {
        return uncut(mesh);
    }
    return recut(&mesh, *sheet).transform([released](Recut made) {
        made.released = released;
        return made;
    });
}

/**
 **/
Edited fixEdges(BRep& mesh, const std::vector<std::array<Index, 2>>& edges) {
    std::expected<Sheet, v3d::type::Failure> sheet = Sheet::of(mesh);
    if (!sheet) {
        return std::unexpected(sheet.error());
    }
    for (const std::array<Index, 2>& ends : edges) {
        if (const Checked there = sheet->has(ends[0]).and_then([&] { return sheet->has(ends[1]); }); !there) {
            return std::unexpected(there.error());
        }
        sheet->fix(ends);
    }
    if (edges.empty()) {
        return uncut(mesh);
    }
    const std::expected<Cut, v3d::type::Failure> made = sheet->cut();
    if (!made) {
        return std::unexpected(made.error());
    }
    const std::optional<std::vector<Index>> had = held(*sheet, *made);
    if (!had) {
        return sheet->rebuild(&mesh, *made);
    }
    const std::vector<bool>* const marks = mesh.attributes().values<bool>(FIXED);
    const bool marked = marks != nullptr && std::ranges::all_of(*had, [marks](Index edge) { return (*marks)[edge]; });
    if (!marked) {
        if (const Checked done = mark(&mesh, *had); !done) {
            return std::unexpected(done.error());
        }
    }
    return uncut(mesh);
}

/**
 **/
Assigned releaseEdges(BRep& mesh, const std::vector<Index>& edges) {
    if (const Checked sound = Sheet::markable(mesh); !sound) {
        return std::unexpected(sound.error());
    }
    const auto missing = std::ranges::find_if(edges, [&mesh](Index edge) { return edge >= mesh.fullEdgeCount(); });
    if (missing != edges.end()) {
        return Sheet::refuse(std::format("it has no edge {}", *missing));
    }
    std::vector<bool>* const marks = mesh.attributes().values<bool>(FIXED);
    if (marks == nullptr) {
        return false;
    }
    bool changed = false;
    for (const Index edge : edges) {
        changed = changed || (*marks)[edge];
        (*marks)[edge] = false;
    }
    if (changed) {
        mesh.touch();
    }
    return changed;
}

};  // namespace v3d::brep::flat
