/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Builder.h"

#include <api/brep/Assign.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/internal/Candidate.h>
#include <api/brep/internal/Faces.h>
#include <api/brep/internal/Welder.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <numeric>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "Built.h"
#include "Options.h"
#include "Polygons.h"

#include <boost/make_shared.hpp>
#include <glm/geometric.hpp>

namespace v3d::brep::build {

namespace {

/**
 * An edge in one direction, from one vertex to another.
 **/
std::uint64_t edgeKey(Index from, Index to) {
    return (static_cast<std::uint64_t>(from) << 32U) | to;
}

/**
 * Where in a triangle's corners a vertex is.
 **/
std::size_t offsetOf(const std::vector<Index>& triangle, Index from) {
    std::size_t start = 0;
    while (triangle[start] != from) {
        start++;
    }
    return start;
}

/**
 * A triangle's corners, or anything held for them, turned to start at an offset.
 **/
std::array<Index, 3> turned(const std::vector<Index>& triangle, std::size_t start) {
    return { triangle[start], triangle[(start + 1) % 3], triangle[(start + 2) % 3] };
}

/**
 * A triangle's corners turned so that the one after `from` is `to`.
 **/
std::array<Index, 3> startingAt(const std::vector<Index>& triangle, Index from) {
    return turned(triangle, offsetOf(triangle, from));
}

float squared(const glm::vec3& vector) {
    return glm::dot(vector, vector);
}

/**
 * Whether the edge from `from` to `to` is at least as long as each of the triangle's other two.
 **/
bool longestEdge(const std::vector<glm::vec3>& positions, const std::array<Index, 3>& corners) {
    const float shared = squared(positions[corners[1]] - positions[corners[0]]);
    return shared >= squared(positions[corners[2]] - positions[corners[1]]) &&
        shared >= squared(positions[corners[0]] - positions[corners[2]]);
}

/**
 * Whether every corner of a quad turns the same way about a normal.
 **/
bool convex(const std::vector<glm::vec3>& positions, const std::array<Index, 4>& quad, const glm::vec3& normal) {
    int turns = 0;
    for (std::size_t corner = 0; corner < 4; corner++) {
        const glm::vec3& before = positions[quad[(corner + 3) % 4]];
        const glm::vec3& at = positions[quad[corner]];
        const glm::vec3& after = positions[quad[(corner + 1) % 4]];
        const float turn = glm::dot(glm::cross(at - before, after - at), normal);
        if (turn == 0.0F) {
            return false;
        }
        turns += turn > 0.0F ? 1 : -1;
    }
    return turns == 4 || turns == -4;
}

/**
 * Whether two of the input's corners hold the same values in every corner attribute, and the
 * same normal.
 **/
bool agree(const Polygons& polygons, Index one, Index other) {
    for (const Layer& layer : polygons.corners) {
        const bool equal = std::visit([one, other](const auto& values) { return values[one] == values[other]; }, layer.values);
        if (!equal) {
            return false;
        }
    }
    if (polygons.normals.empty()) {
        return true;
    }
    const glm::vec3& first = polygons.normals[one];
    const glm::vec3& second = polygons.normals[other];
    const float lengths = glm::length(first) * glm::length(second);
    return !(lengths > 0.0F) || glm::dot(first, second) >= SAME_NORMAL * lengths;
}

/**
 * Whether two triangles that share the edge from `from` to `to` are the halves of a quad. The
 * edge must be the longest of each, as a quad's diagonal is. The quad they make must be convex
 * about a normal.
 **/
bool makesQuad(const internal::Faces& faces, const std::array<std::size_t, 2>& triangles, Index from, Index to, const glm::vec3& normal) {
    const std::array<Index, 3> one = startingAt(faces.loops[triangles[0]], from);
    const std::array<Index, 3> other = startingAt(faces.loops[triangles[1]], to);
    if (!longestEdge(faces.positions, one) || !longestEdge(faces.positions, other)) {
        return false;
    }
    const std::array<Index, 4> quad{ one[1], one[2], one[0], other[2] };
    return convex(faces.positions, quad, normal);
}

/**
 * Whether two triangles hold the same values at both ends of the edge from `from` to `to`,
 * which the first runs along and the second runs back along. The quad they would make keeps one
 * corner at each end, so the two must hold the same.
 **/
bool agreeAlong(const Polygons& polygons, const internal::Faces& faces, const std::array<std::size_t, 2>& triangles, Index from, Index to) {
    const std::array<Index, 3> one = turned(faces.sources[triangles[0]], offsetOf(faces.loops[triangles[0]], from));
    const std::array<Index, 3> other = turned(faces.sources[triangles[1]], offsetOf(faces.loops[triangles[1]], to));
    return agree(polygons, one[0], other[1]) && agree(polygons, one[1], other[0]);
}

/**
 * Join pairs of triangles back into quads, in place. A joined pair leaves the quad in the first
 * triangle's place and an empty loop in the second's.
 **/
void joinTriangles(const Polygons& polygons, internal::Faces* faces, float maximum) {
    const std::vector<glm::vec3>& positions = faces->positions;
    std::vector<std::vector<Index>>* loops = &faces->loops;
    std::vector<std::vector<Index>>* sources = &faces->sources;
    // an edge two triangles run along in the same direction is left as it is, for mesh() to
    // refuse, rather than joined away
    std::unordered_map<std::uint64_t, std::size_t> triangleOf;
    std::unordered_set<std::uint64_t> crowded;
    std::vector<glm::vec3> normals(loops->size(), glm::vec3(0.0F));
    for (std::size_t loop = 0; loop < loops->size(); loop++) {
        const std::vector<Index>& corners = (*loops)[loop];
        if (corners.size() != 3) {
            continue;
        }
        const glm::vec3 normal = glm::cross(positions[corners[1]] - positions[corners[0]],
            positions[corners[2]] - positions[corners[0]]);
        const float length = glm::length(normal);
        if (length <= 0.0F) {
            continue;
        }
        normals[loop] = normal / length;
        for (std::size_t corner = 0; corner < 3; corner++) {
            const std::uint64_t key = edgeKey(corners[corner], corners[(corner + 1) % 3]);
            if (!triangleOf.emplace(key, loop).second) {
                crowded.insert(key);
            }
        }
    }

    std::vector<internal::Candidate> candidates;
    for (const auto& [key, first] : triangleOf) {
        const Index from = static_cast<Index>(key >> 32U);
        const Index to = static_cast<Index>(key & 0xFFFFFFFFULL);
        const auto across = triangleOf.find(edgeKey(to, from));
        if (across == triangleOf.end() || across->second <= first || crowded.contains(key) ||
            crowded.contains(across->first)) {
            continue;
        }
        const std::size_t second = across->second;
        const float angle = std::acos(std::clamp(glm::dot(normals[first], normals[second]), -1.0F, 1.0F));
        if (angle > maximum) {
            continue;
        }
        if (!makesQuad(*faces, { first, second }, from, to, normals[first] + normals[second]) ||
            !agreeAlong(polygons, *faces, { first, second }, from, to)) {
            continue;
        }
        candidates.push_back({ angle, first, second, from, to });
    }

    std::sort(candidates.begin(), candidates.end(), [](const internal::Candidate& left, const internal::Candidate& right) {
        return std::tie(left.angle, left.first, left.second) < std::tie(right.angle, right.first, right.second);
    });

    std::vector<bool> joined(loops->size(), false);
    for (const internal::Candidate& candidate : candidates) {
        if (joined[candidate.first] || joined[candidate.second]) {
            continue;
        }
        joined[candidate.first] = true;
        joined[candidate.second] = true;
        // the first runs from, to, c and the second to, from, q. The quad drops the edge between
        // from and to and keeps the other four in loop order
        const std::size_t oneAt = offsetOf((*loops)[candidate.first], candidate.from);
        const std::size_t otherAt = offsetOf((*loops)[candidate.second], candidate.to);
        const std::array<Index, 3> one = turned((*loops)[candidate.first], oneAt);
        const std::array<Index, 3> other = turned((*loops)[candidate.second], otherAt);
        const std::array<Index, 3> oneFrom = turned((*sources)[candidate.first], oneAt);
        const std::array<Index, 3> otherFrom = turned((*sources)[candidate.second], otherAt);
        (*loops)[candidate.first] = { one[1], one[2], one[0], other[2] };
        (*sources)[candidate.first] = { oneFrom[1], oneFrom[2], oneFrom[0], otherFrom[2] };
        (*loops)[candidate.second].clear();
        (*sources)[candidate.second].clear();
    }
}

/**
 * Nothing when the counts and the points can be read, or why they cannot.
 **/
std::expected<void, v3d::type::Failure> checkInput(const Polygons& polygons) {
    std::size_t total = 0;
    for (const std::uint32_t count : polygons.counts) {
        total += count;
    }
    if (total != polygons.indices.size()) {
        return v3d::type::fail("the faces have " + std::to_string(total) + " corners between them, and there are " +
            std::to_string(polygons.indices.size()) + " indices");
    }
    for (std::size_t point = 0; point < polygons.points.size(); point++) {
        const glm::vec3& position = polygons.points[point];
        if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z)) {
            return v3d::type::fail("point " + std::to_string(point) + " is not finite");
        }
    }
    if (!polygons.normals.empty() && polygons.normals.size() != polygons.indices.size()) {
        return v3d::type::fail("there are " + std::to_string(polygons.normals.size()) + " normals for " +
            std::to_string(polygons.indices.size()) + " corners");
    }
    Attributes corners;
    for (const Layer& layer : polygons.corners) {
        if (layer.domain != Domain::Corner) {
            return v3d::type::fail("attribute " + layer.name + " is given for the corners and is not on the corner domain");
        }
        const std::expected<Layer*, v3d::type::Failure> added = corners.add(layer.name, layer.domain, layer.type, 0);
        if (!added) {
            return std::unexpected(added.error());
        }
        (*added)->values = layer.values;
    }
    Attributes::Counts counts{};
    counts[static_cast<std::size_t>(Domain::Corner)] = polygons.indices.size();
    return corners.validate(counts);
}

/**
 * Read every face into a loop of vertices. A face with fewer than three distinct corners is
 * counted and left out.
 *
 * @return nothing when every face can be read, or why one cannot
 **/
std::expected<void, v3d::type::Failure> readFaces(const Polygons& polygons, const Options& options, internal::Faces* faces) {
    internal::Welder welder(polygons, &faces->positions);
    if (!options.weld) {
        faces->positions = polygons.points;
        faces->vertices.resize(polygons.points.size());
        std::iota(faces->vertices.begin(), faces->vertices.end(), Index{ 0 });
    }
    faces->loops.reserve(polygons.counts.size());
    std::size_t next = 0;
    for (std::size_t face = 0; face < polygons.counts.size(); face++) {
        std::vector<Index> loop;
        std::vector<Index> source;
        for (std::uint32_t corner = 0; corner < polygons.counts[face]; corner++) {
            const Index from = static_cast<Index>(next);
            const std::uint32_t point = polygons.indices[next++];
            if (point >= polygons.points.size()) {
                return v3d::type::fail("face " + std::to_string(face) + " names point " + std::to_string(point) +
                    ", and there are " + std::to_string(polygons.points.size()));
            }
            const Index vertex = options.weld ? welder.vertex(point) : point;
            if (loop.empty() || loop.back() != vertex) {
                loop.push_back(vertex);
                source.push_back(from);
            }
        }
        while (loop.size() > 1 && loop.back() == loop.front()) {
            loop.pop_back();
            source.pop_back();
        }
        if (loop.size() < 3) {
            faces->skipped++;
            continue;
        }
        std::vector<Index> sorted = loop;
        std::sort(sorted.begin(), sorted.end());
        if (std::adjacent_find(sorted.begin(), sorted.end()) != sorted.end()) {
            return v3d::type::fail("face " + std::to_string(face) + " visits one vertex twice");
        }
        if (options.winding == Winding::CounterClockwise) {
            std::reverse(loop.begin(), loop.end());
            std::reverse(source.begin(), source.end());
        }
        faces->corners += loop.size();
        faces->loops.push_back(std::move(loop));
        faces->sources.push_back(std::move(source));
    }
    if (options.weld) {
        faces->vertices = welder.vertices();
    }
    return {};
}

/**
 * Make the mesh's half edges and faces, and pair each half edge with the one that runs the
 * other way between the same two vertices. A half edge ends at its corner and starts at the
 * corner before it. A pair is given one numbered edge, and a half edge without a pair one of
 * its own. Each half edge takes its corner's values from the input corner it was read from.
 *
 * @return nothing when every edge is sound, or why two faces cannot share one
 **/
std::expected<void, v3d::type::Failure> linkFaces(const Polygons& polygons, const internal::Faces& faces, BRep::Snapshot* parts, std::vector<Index>* sources) {
    parts->vertices.reserve(faces.positions.size());
    for (const glm::vec3& position : faces.positions) {
        parts->vertices.emplace_back(position);
    }
    parts->faces.reserve(faces.loops.size());
    parts->edges.reserve(faces.corners);

    std::unordered_map<std::uint64_t, Index> edgeFrom;
    edgeFrom.reserve(faces.corners);
    std::vector<glm::vec3> corners;
    sources->reserve(faces.corners);
    for (std::size_t entry = 0; entry < faces.loops.size(); entry++) {
        const std::vector<Index>& loop = faces.loops[entry];
        const Index face = static_cast<Index>(parts->faces.size());
        const Index first = static_cast<Index>(parts->edges.size());
        corners.clear();
        for (std::size_t corner = 0; corner < loop.size(); corner++) {
            const Index from = loop[(corner + loop.size() - 1) % loop.size()];
            const Index to = loop[corner];
            const Index id = static_cast<Index>(parts->edges.size());
            if (!edgeFrom.emplace(edgeKey(from, to), id).second) {
                return v3d::type::fail("two faces run from vertex " + std::to_string(from) + " to vertex " +
                    std::to_string(to) + ": more than two faces meet there, or the faces disagree about which side is outside");
            }
            HalfEdge half(to);
            half.face(face);
            half.next(first + static_cast<Index>((corner + 1) % loop.size()));
            const auto across = edgeFrom.find(edgeKey(to, from));
            if (across != edgeFrom.end()) {
                half.pair(across->second);
                half.fullEdge(parts->edges[across->second].fullEdge());
                parts->edges[across->second].pair(id);
            } else {
                half.fullEdge(static_cast<Index>(parts->fullEdges++));
            }
            parts->edges.push_back(half);
            sources->push_back(faces.sources[entry][corner]);
            corners.push_back(faces.positions[to]);
        }
        parts->faces.emplace_back(newellNormal(corners), first);
    }
    for (const Layer& layer : polygons.corners) {
        // checkInput() has added every layer to attributes of their own, so each adds here
        parts->attributes.add(layer.name, Domain::Corner, layer.type, 0).value()->values = layer.values;
    }
    parts->attributes.select(Domain::Corner, *sources);
    return {};
}

};  // namespace

std::expected<Built, v3d::type::Failure> mesh(const Polygons& polygons, const Options& options) {
    if (auto checked = checkInput(polygons); !checked) {
        return std::unexpected(std::move(checked.error()));
    }
    internal::Faces faces;
    if (auto read = readFaces(polygons, options, &faces); !read) {
        return std::unexpected(std::move(read.error()));
    }
    Built built;
    built.skipped = faces.skipped;
    built.vertices = faces.vertices;
    if (options.joinTriangles) {
        joinTriangles(polygons, &faces, options.joinAngle);
        faces.loops.erase(std::remove_if(faces.loops.begin(), faces.loops.end(),
            [](const std::vector<Index>& loop) { return loop.empty(); }), faces.loops.end());
        faces.sources.erase(std::remove_if(faces.sources.begin(), faces.sources.end(),
            [](const std::vector<Index>& source) { return source.empty(); }), faces.sources.end());
    }
    BRep::Snapshot parts;
    std::vector<Index> sources;
    if (auto linked = linkFaces(polygons, faces, &parts, &sources); !linked) {
        return std::unexpected(std::move(linked.error()));
    }
    built.mesh = boost::make_shared<BRep>();
    built.mesh->restore(parts);
    if (!polygons.normals.empty()) {
        std::vector<glm::vec3> normals;
        normals.reserve(sources.size());
        for (const Index source : sources) {
            normals.push_back(polygons.normals[source]);
        }
        // a new mesh holds no attribute setNormals() could refuse, and the count is its corners
        std::ignore = setNormals(*built.mesh, normals);
    }
    return built;
}

};  // namespace v3d::brep::build
