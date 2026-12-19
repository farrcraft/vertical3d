/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Triangulation.h"

#include <api/brep/internal/Carried.h>
#include <api/brep/internal/Copies.h>
#include <api/brep/internal/CornerSources.h>
#include <api/brep/internal/Outline.h>
#include <api/brep/internal/Smoothing.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include "Attributes.h"
#include "BRep.h"
#include "Layer.h"
#include "Face.h"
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
 * The normal a face is lit by: its stored one, or one from its points when that is zero, or +z
 * when neither has a direction.
 **/
glm::vec3 faceNormal(const BRep& mesh, Index face) {
    const glm::vec3 stored = mesh.face(face)->normal();
    if (glm::length(stored) > SHORTEST) {
        return glm::normalize(stored);
    }
    const glm::vec3 found = newellNormal(mesh, face);
    if (glm::length(found) > SHORTEST) {
        return found;
    }
    return glm::vec3(0.0F, 0.0F, 1.0F);
}

internal::Outline outline(const BRep& mesh, Index face) {
    internal::Outline result;
    // a half edge ends at a vertex, so the loop's ends are its corners in loop order. The loop
    // runs clockwise seen from outside, so the reverse is counter-clockwise
    for (const Index edge : faceLoop(mesh, face)) {
        result.corners.insert(result.corners.begin(), mesh.edge(edge)->vertex());
    }

    // the plane is seen from outside, so a counter-clockwise loop turns positive in it
    const glm::vec3 normal = faceNormal(mesh, face);
    const glm::vec3 helper = std::abs(normal.x) < 0.9F ? glm::vec3(1.0F, 0.0F, 0.0F) : glm::vec3(0.0F, 1.0F, 0.0F);
    const glm::vec3 u = glm::normalize(glm::cross(helper, normal));
    const glm::vec3 v = glm::cross(normal, u);
    for (const Index corner : result.corners) {
        const glm::vec3 point = mesh.vertex(corner)->point();
        result.flat.emplace_back(glm::dot(point, u), glm::dot(point, v));
    }
    return result;
}

/**
 * Where an ear is among the corners left: one that turns the right way and holds no other
 * corner inside the triangle it makes with its neighbours.
 **/
std::optional<std::size_t> ear(const internal::Outline& shape, const std::vector<std::size_t>& left) {
    for (std::size_t index = 0; index < left.size(); index++) {
        const std::size_t before = left[(index + left.size() - 1) % left.size()];
        const std::size_t at = left[index];
        const std::size_t after = left[(index + 1) % left.size()];
        if (turn(shape.flat[before], shape.flat[at], shape.flat[after]) <= 0.0F) {
            continue;
        }
        const bool empty = std::none_of(left.begin(), left.end(), [&](std::size_t other) {
            return other != before && other != at && other != after &&
                inside(shape.flat[other], { shape.flat[before], shape.flat[at], shape.flat[after] });
        });
        if (empty) {
            return index;
        }
    }
    return std::nullopt;
}

/**
 * The half edge before each half edge in its loop, or INVALID_ID for one nothing follows.
 **/
std::vector<Index> previous(const BRep& mesh) {
    std::vector<Index> before(mesh.edgeCount(), INVALID_ID);
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        const Index next = mesh.edge(edge)->next();
        if (next < before.size()) {
            before[next] = edge;
        }
    }
    return before;
}

/**
 * Which faces are flat and which edges sharp, from the mesh's flat attribute on faces and sharp
 * attribute on edges.
 **/
internal::Smoothing smoothingOf(const BRep& mesh) {
    internal::Smoothing smoothing;
    const Layer* flat = mesh.attributes().find(Attributes::FLAT);
    const Layer* sharp = mesh.attributes().find(Attributes::SHARP);
    if (flat != nullptr && flat->domain == Domain::Face) {
        smoothing.flat = std::get_if<std::vector<bool>>(&flat->values);
    }
    if (sharp != nullptr && sharp->domain == Domain::Edge) {
        smoothing.sharp = std::get_if<std::vector<bool>>(&sharp->values);
    }
    return smoothing;
}

/**
 * The face on the other side of a half edge, when the surface carries on smooth across it: the
 * edge has a pair, is not sharp, and the face beyond is not flat.
 **/
std::optional<Index> smoothAcross(const BRep& mesh, const internal::Smoothing& smoothing, Index edge) {
    const Index pair = mesh.edge(edge)->pair();
    if (pair == INVALID_ID || smoothing.isSharp(mesh.edge(edge)->fullEdge())) {
        return std::nullopt;
    }
    const Index beyond = mesh.edge(pair)->face();
    if (beyond == INVALID_ID || smoothing.isFlat(beyond)) {
        return std::nullopt;
    }
    return pair;
}

/**
 * The normal a corner is lit by. A flat face's corner has the face's normal. A smooth face's
 * corner has the average of the normals of the smooth faces round its vertex, as far as a sharp
 * edge, a flat face or the boundary either way.
 **/
glm::vec3 cornerNormal(const BRep& mesh, const internal::Smoothing& smoothing, const std::vector<Index>& before, Index corner) {
    const Index face = mesh.edge(corner)->face();
    const glm::vec3 own = faceNormal(mesh, face);
    if (smoothing.isFlat(face)) {
        return own;
    }
    glm::vec3 sum = own;
    // across the edge arriving at the vertex, the corner beyond is the half edge before the pair
    bool round = false;
    Index at = corner;
    for (std::size_t turn = 0; turn < mesh.edgeCount(); turn++) {
        const std::optional<Index> pair = smoothAcross(mesh, smoothing, at);
        if (!pair || before[*pair] == INVALID_ID) {
            break;
        }
        at = before[*pair];
        if (at == corner) {
            round = true;
            break;
        }
        sum += faceNormal(mesh, mesh.edge(at)->face());
    }
    // across the edge leaving the vertex, the corner beyond is the pair itself
    at = corner;
    for (std::size_t turn = 0; !round && turn < mesh.edgeCount(); turn++) {
        const Index leaving = mesh.edge(at)->next();
        if (leaving == INVALID_ID) {
            break;
        }
        const std::optional<Index> pair = smoothAcross(mesh, smoothing, leaving);
        if (!pair || *pair == corner) {
            break;
        }
        at = *pair;
        sum += faceNormal(mesh, mesh.edge(at)->face());
    }
    // faces that face opposite ways cancel, and the corner's own face lights it
    return glm::length(sum) > SHORTEST ? glm::normalize(sum) : own;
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
 * The normal each vertex has when the faces round it are averaged.
 **/
std::vector<glm::vec3> vertexNormals(const BRep& mesh) {
    std::vector<glm::vec3> sums(mesh.vertexCount(), glm::vec3(0.0F));
    std::vector<std::optional<glm::vec3>> firsts(mesh.vertexCount());
    for (Index face = 0; face < mesh.faceCount(); face++) {
        const glm::vec3 normal = faceNormal(mesh, face);
        for (const Index edge : faceLoop(mesh, face)) {
            const Index corner = mesh.edge(edge)->vertex();
            sums[corner] += normal;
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
    sources.smoothing = smoothingOf(mesh);
    sources.before = previous(mesh);
    if (normals == Normals::Vertex) {
        sources.averaged = vertexNormals(mesh);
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
            carried.normal = cornerNormal(mesh, sources.smoothing, sources.before, corner);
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
    std::vector<std::array<Index, 3>> triangles;
    const internal::Outline shape = outline(mesh, face);
    if (shape.corners.size() < 3) {
        return triangles;
    }

    // cut off an ear at a time until one triangle is left
    std::vector<std::size_t> left(shape.corners.size());
    for (std::size_t index = 0; index < left.size(); index++) {
        left[index] = index;
    }
    while (left.size() > 3) {
        const std::optional<std::size_t> found = ear(shape, left);
        if (!found) {
            // nothing turns the right way, so the face has no area to cut: fan what is left
            for (std::size_t index = 1; index + 1 < left.size(); index++) {
                triangles.push_back({ shape.corners[left[0]], shape.corners[left[index]], shape.corners[left[index + 1]] });
            }
            return triangles;
        }
        const std::size_t index = *found;
        triangles.push_back({ shape.corners[left[(index + left.size() - 1) % left.size()]], shape.corners[left[index]],
            shape.corners[left[(index + 1) % left.size()]] });
        left.erase(left.begin() + static_cast<std::ptrdiff_t>(index));
    }
    triangles.push_back({ shape.corners[left[0]], shape.corners[left[1]], shape.corners[left[2]] });
    return triangles;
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
