/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Triangulation.h"

#include <api/brep/internal/Carried.h>
#include <api/brep/internal/Copies.h>
#include <api/brep/internal/CornerSources.h>
#include <api/brep/internal/Fans.h>
#include <api/brep/internal/Outline.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include "Attributes.h"
#include "BRep.h"
#include "Layer.h"
#include "HalfEdge.h"
#include "Index.h"
#include "Topology.h"
#include "Vertex.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::brep {

namespace {

using internal::faceNormal;

/**
 * A normal shorter than this has no direction.
 **/
constexpr float SHORTEST = 1.0e-6F;

/**
 * Twice the signed area of the triangle from an origin along one point and toward another,
 * positive when it winds counter-clockwise.
 **/
float turn(const glm::vec2& origin, const glm::vec2& along, const glm::vec2& toward) {
    return ((along.x - origin.x) * (toward.y - origin.y)) - ((along.y - origin.y) * (toward.x - origin.x));
}

/**
 * Whether a point is inside a counter-clockwise triangle or on its edge.
 **/
bool inside(const glm::vec2& point, const std::array<glm::vec2, 3>& triangle) {
    return turn(triangle[0], triangle[1], point) >= 0.0F && turn(triangle[1], triangle[2], point) >= 0.0F &&
        turn(triangle[2], triangle[0], point) >= 0.0F;
}

/**
 * Where points land in the plane through the origin with a normal, seen from the side the normal
 * points to, so a loop counter-clockwise about the normal turns positive in it.
 **/
std::vector<glm::vec2> flatten(const std::vector<glm::vec3>& points, const glm::vec3& normal) {
    const glm::vec3 helper = std::abs(normal.x) < 0.9F ? glm::vec3(1.0F, 0.0F, 0.0F) : glm::vec3(0.0F, 1.0F, 0.0F);
    const glm::vec3 u = glm::normalize(glm::cross(helper, normal));
    const glm::vec3 v = glm::cross(normal, u);
    std::vector<glm::vec2> flat;
    flat.reserve(points.size());
    for (const glm::vec3& point : points) {
        flat.emplace_back(glm::dot(point, u), glm::dot(point, v));
    }
    return flat;
}

internal::Outline outline(const BRep& mesh, Index face) {
    internal::Outline result;
    // a half edge ends at a vertex, so the loop's ends are its corners in loop order. The loop
    // runs clockwise seen from outside, so the reverse is counter-clockwise
    for (const Index edge : faceLoop(mesh, face)) {
        result.corners.insert(result.corners.begin(), mesh.edge(edge)->vertex());
    }
    std::vector<glm::vec3> points;
    points.reserve(result.corners.size());
    for (const Index corner : result.corners) {
        points.push_back(mesh.vertex(corner)->point());
    }
    result.flat = flatten(points, faceNormal(mesh, face));
    return result;
}

/**
 * Where an ear is among the corners left: one that turns the right way and holds no other
 * corner inside the triangle it makes with its neighbours.
 **/
std::optional<std::size_t> ear(const std::vector<glm::vec2>& flat, const std::vector<std::size_t>& left) {
    for (std::size_t index = 0; index < left.size(); index++) {
        const std::size_t before = left[(index + left.size() - 1) % left.size()];
        const std::size_t at = left[index];
        const std::size_t after = left[(index + 1) % left.size()];
        if (turn(flat[before], flat[at], flat[after]) <= 0.0F) {
            continue;
        }
        const bool empty = std::none_of(left.begin(), left.end(), [&](std::size_t other) {
            return other != before && other != at && other != after && inside(flat[other], { flat[before], flat[at], flat[after] });
        });
        if (empty) {
            return index;
        }
    }
    return std::nullopt;
}

/**
 * The triangles a loop is cut into, as positions in it, by cutting off an ear at a time until
 * one triangle is left. A loop of fewer than three points gives nothing.
 **/
std::vector<std::array<std::size_t, 3>> clip(const std::vector<glm::vec2>& flat) {
    std::vector<std::array<std::size_t, 3>> triangles;
    if (flat.size() < 3) {
        return triangles;
    }
    std::vector<std::size_t> left(flat.size());
    for (std::size_t index = 0; index < left.size(); index++) {
        left[index] = index;
    }
    while (left.size() > 3) {
        const std::optional<std::size_t> found = ear(flat, left);
        if (!found) {
            // nothing turns the right way, so the loop has no area to cut: fan what is left
            for (std::size_t index = 1; index + 1 < left.size(); index++) {
                triangles.push_back({ left[0], left[index], left[index + 1] });
            }
            return triangles;
        }
        const std::size_t index = *found;
        triangles.push_back({ left[(index + left.size() - 1) % left.size()], left[index], left[(index + 1) % left.size()] });
        left.erase(left.begin() + static_cast<std::ptrdiff_t>(index));
    }
    triangles.push_back({ left[0], left[1], left[2] });
    return triangles;
}

/**
 * The first attribute of a type on any of some domains, in the order the attributes were added.
 **/
const Layer* firstOf(const BRep& mesh, Type type, std::initializer_list<Domain> domains) {
    for (const Layer& layer : mesh.attributes().layers()) {
        if (layer.type == type && std::find(domains.begin(), domains.end(), layer.domain) != domains.end()) {
            return &layer;
        }
    }
    return nullptr;
}

/**
 * A layer's value for a corner, from the corner or from the vertex it is at.
 **/
template <typename T>
T valueAt(const BRep& mesh, const Layer& layer, Index corner) {
    const std::vector<T>& values = std::get<std::vector<T>>(layer.values);
    return layer.domain == Domain::Point ? values[mesh.edge(corner)->vertex()] : values[corner];
}

/**
 * The normal each vertex has when the faces round it are averaged, each weighted by its angle at
 * the vertex.
 **/
std::vector<glm::vec3> vertexNormals(const BRep& mesh) {
    std::vector<glm::vec3> sums(mesh.vertexCount(), glm::vec3(0.0F));
    std::vector<std::optional<glm::vec3>> firsts(mesh.vertexCount());
    for (Index face = 0; face < mesh.faceCount(); face++) {
        const glm::vec3 normal = faceNormal(mesh, face);
        const std::vector<Index> loop = faceLoop(mesh, face);
        for (std::size_t at = 0; at < loop.size(); at++) {
            const Index corner = mesh.edge(loop[at])->vertex();
            const glm::vec3 point = mesh.vertex(corner)->point();
            const glm::vec3 in = mesh.vertex(mesh.edge(loop[(at + loop.size() - 1) % loop.size()])->vertex())->point() - point;
            const glm::vec3 out = mesh.vertex(mesh.edge(loop[(at + 1) % loop.size()])->vertex())->point() - point;
            const bool open = glm::length(in) > SHORTEST && glm::length(out) > SHORTEST;
            const float angle = open ? std::acos(std::clamp(glm::dot(glm::normalize(in), glm::normalize(out)), -1.0F, 1.0F)) : 0.0F;
            sums[corner] += normal * angle;
            if (!firsts[corner]) {
                firsts[corner] = normal;
            }
        }
    }
    std::vector<glm::vec3> normals;
    normals.reserve(mesh.vertexCount());
    for (Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        // faces that face opposite ways cancel, and the first of them lights the vertex
        const glm::vec3 first = firsts[vertex].value_or(glm::vec3(0.0F, 0.0F, 1.0F));
        normals.push_back(glm::length(sums[vertex]) > SHORTEST ? glm::normalize(sums[vertex]) : first);
    }
    return normals;
}

/**
 * Where the values each corner of a mesh carries come from, for the normals asked for.
 **/
internal::CornerSources sourcesOf(const BRep& mesh, Normals normals) {
    internal::CornerSources sources;
    sources.mesh = &mesh;
    sources.normals = normals;
    if (normals == Normals::Vertex) {
        sources.averaged = vertexNormals(mesh);
    } else if (normals == Normals::Stored) {
        sources.stored = cornerNormals(mesh);
    }
    sources.uvs = firstOf(mesh, Type::Uv, { Domain::Corner });
    sources.colors = firstOf(mesh, Type::Color, { Domain::Corner, Domain::Point });
    return sources;
}

/**
 * What a corner carries.
 **/
internal::Carried carriedAt(const internal::CornerSources& sources, Index corner) {
    const BRep& mesh = *sources.mesh;
    const Index face = mesh.edge(corner)->face();
    internal::Carried carried;
    switch (sources.normals) {
        case Normals::Face:
            carried.normal = faceNormal(mesh, face);
            break;
        case Normals::Vertex:
            carried.normal = sources.averaged[mesh.edge(corner)->vertex()];
            break;
        case Normals::Stored:
            carried.normal = sources.stored[corner];
            break;
    }
    if (sources.uvs != nullptr) {
        carried.uv = valueAt<glm::vec2>(mesh, *sources.uvs, corner);
    }
    if (sources.colors != nullptr) {
        carried.color = valueAt<glm::vec4>(mesh, *sources.colors, corner);
    }
    return carried;
}

/**
 * Add a triangle's corner at a vertex, sharing the copy of the vertex that carries the same
 * values, or making one.
 **/
void addCopy(const BRep& mesh, internal::Copies* copies, Index vertex, const internal::Carried& carried) {
    std::vector<std::pair<internal::Carried, std::uint32_t>>& made = copies->made[vertex];
    const auto copy = std::find_if(made.begin(), made.end(),
        [&carried](const std::pair<internal::Carried, std::uint32_t>& one) { return one.first == carried; });
    Triangles& result = copies->result;
    if (copy != made.end()) {
        result.indices.push_back(copy->second);
        return;
    }
    const std::uint32_t index = static_cast<std::uint32_t>(result.positions.size());
    made.emplace_back(carried, index);
    result.indices.push_back(index);
    result.positions.push_back(mesh.vertex(vertex)->point());
    result.normals.push_back(carried.normal);
    if (copies->withUvs) {
        result.uvs.push_back(carried.uv);
    }
    if (copies->withColors) {
        result.colors.push_back(carried.color);
    }
}

};  // namespace

/**
 **/
std::vector<std::array<Index, 3>> triangulateFace(const BRep& mesh, Index face) {
    const internal::Outline shape = outline(mesh, face);
    std::vector<std::array<Index, 3>> triangles;
    for (const std::array<std::size_t, 3>& cut : clip(shape.flat)) {
        triangles.push_back({ shape.corners[cut[0]], shape.corners[cut[1]], shape.corners[cut[2]] });
    }
    return triangles;
}

/**
 **/
std::vector<std::array<std::size_t, 3>> triangulatePolygon(std::span<const glm::vec3> points) {
    // Newell's normal, which a loop of any shape gives, pointing the way it turns
    glm::vec3 normal(0.0F);
    for (std::size_t index = 0; index < points.size(); index++) {
        const glm::vec3& at = points[index];
        const glm::vec3& next = points[(index + 1) % points.size()];
        normal += glm::vec3((at.y - next.y) * (at.z + next.z), (at.z - next.z) * (at.x + next.x), (at.x - next.x) * (at.y + next.y));
    }
    normal = glm::length(normal) > SHORTEST ? glm::normalize(normal) : glm::vec3(0.0F, 0.0F, 1.0F);
    return clip(flatten(std::vector<glm::vec3>(points.begin(), points.end()), normal));
}

/**
 **/
std::vector<glm::vec3> cornerNormals(const BRep& mesh) {
    const internal::Fans fans(mesh);
    const Layer* custom = mesh.attributes().find(Attributes::CUSTOM_NORMAL);
    const std::vector<glm::vec2>* held = nullptr;
    if (custom != nullptr && custom->domain == Domain::Corner && custom->type == Type::Float2) {
        held = std::get_if<std::vector<glm::vec2>>(&custom->values);
    }
    std::vector<glm::vec3> normals;
    normals.reserve(mesh.edgeCount());
    for (Index corner = 0; corner < mesh.edgeCount(); corner++) {
        normals.push_back(held != nullptr && corner < held->size() ? fans.decode(corner, (*held)[corner]) : fans.derived(corner));
    }
    return normals;
}

/**
 **/
Triangles triangulate(const BRep& mesh, Normals normals) {
    const internal::CornerSources sources = sourcesOf(mesh, normals);
    internal::Copies copies;
    copies.withUvs = sources.uvs != nullptr;
    copies.withColors = sources.colors != nullptr;
    copies.made.resize(mesh.vertexCount());
    for (Index face = 0; face < mesh.faceCount(); face++) {
        std::vector<std::pair<Index, Index>> cornerAt;
        for (const Index edge : faceLoop(mesh, face)) {
            cornerAt.emplace_back(mesh.edge(edge)->vertex(), edge);
        }
        for (const std::array<Index, 3>& triangle : triangulateFace(mesh, face)) {
            for (const Index vertex : triangle) {
                const Index corner = std::find_if(cornerAt.begin(), cornerAt.end(),
                    [vertex](const std::pair<Index, Index>& at) { return at.first == vertex; })->second;
                addCopy(mesh, &copies, vertex, carriedAt(sources, corner));
            }
        }
    }
    return copies.result;
}

};  // namespace v3d::brep
