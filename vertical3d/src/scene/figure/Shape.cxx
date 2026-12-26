/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shape.h"

#include <api/animation/rig/attachment/Mesh.h>
#include <api/animation/rig/attachment/Vertices.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/weight/Influence.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "Places.h"

#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::figure {

namespace {

namespace attachment = v3d::animation::rig::attachment;
using v3d::brep::Index;

/**
 * Give the engine's mesh the UVs and the triangles of a geometry.
 * @return the vertex each of the engine's points is of. A vertex has a point for each of its UVs
 **/
std::vector<Index> pointsOf(const v3d::brep::BRep& mesh, attachment::Mesh* made) {
    const std::vector<glm::vec2>& uvs = *mesh.attributes().values<glm::vec2>(v3d::brep::Attributes::UV);
    std::vector<std::vector<glm::vec2>> held(mesh.vertexCount());
    // each corner of each triangle, as a vertex and the place of its UV among that vertex's
    std::vector<std::pair<Index, std::size_t>> corners;
    for (Index face = 0; face < mesh.faceCount(); face++) {
        std::map<Index, std::size_t> places;
        for (const Index corner : v3d::brep::faceLoop(mesh, face)) {
            const Index vertex = mesh.edge(corner)->vertex();
            std::vector<glm::vec2>& known = held[vertex];
            const auto found = std::ranges::find(known, uvs[corner]);
            places[vertex] = static_cast<std::size_t>(found - known.begin());
            if (found == known.end()) {
                known.push_back(uvs[corner]);
            }
        }
        for (const std::array<Index, 3>& triangle : v3d::brep::triangulateFace(mesh, face)) {
            for (const Index vertex : triangle) {
                corners.emplace_back(vertex, places.at(vertex));
            }
        }
    }
    std::vector<Index> vertices;
    std::vector<std::size_t> first(held.size(), 0);
    for (Index vertex = 0; vertex < held.size(); vertex++) {
        first[vertex] = vertices.size();
        for (const glm::vec2& uv : held[vertex]) {
            vertices.push_back(vertex);
            made->uvs.emplace_back(uv.x, 1.0F - uv.y);
        }
    }
    made->triangles.reserve(corners.size());
    for (const auto& [vertex, place] : corners) {
        made->triangles.push_back(static_cast<std::uint16_t>(first[vertex] + place));
    }
    return vertices;
}

/**
 * The share each bound joint has of one vertex, which sum to one, or none for a vertex in no group
 * that is bound.
 * @param bound the place in the rig of the joint each group follows
 **/
std::vector<attachment::Vertices::Influence> sharesOf(const v3d::brep::weight::Influences& weights, const std::map<Index, std::uint16_t>& bound) {
    std::vector<attachment::Vertices::Influence> shares;
    float sum = 0.0F;
    for (const v3d::brep::weight::Influence& each : weights) {
        const auto joint = bound.find(each.group);
        if (joint != bound.end() && each.weight > 0.0F) {
            shares.push_back({ .joint = joint->second, .weight = each.weight });
            sum += each.weight;
        }
    }
    for (attachment::Vertices::Influence& each : shares) {
        each.weight /= sum;
    }
    return shares;
}

};  // namespace

/**
 **/
std::expected<attachment::Mesh, v3d::type::Failure> shapeOf(const item::flat::Mesh& mesh, const Standing& standing, const Places& joints) {
    const v3d::brep::BRep& geometry = *mesh.geometry;
    attachment::Mesh made;
    const std::vector<Index> vertices = pointsOf(geometry, &made);
    const auto at = [&geometry](Index vertex) { return glm::vec3(glm::vec2(geometry.vertex(vertex)->point()), 1.0F); };
    if (mesh.binds.empty()) {
        for (const Index vertex : vertices) {
            made.vertices.positions.emplace_back(standing.setup * at(vertex));
        }
        return made;
    }
    std::map<Index, std::uint16_t> bound;
    // from where a point stands on the slot's joint to the space the binds are measured from
    glm::mat3 standingOn(1.0F);
    bool held = false;
    for (const item::flat::Mesh::Bind& bind : mesh.binds) {
        const std::optional<std::size_t> joint = joints.of(bind.joint);
        if (!joint) {
            return v3d::type::fail("is bound to a joint that is not in the figure");
        }
        const auto group = std::ranges::find(geometry.groups(), bind.group);
        bound[static_cast<Index>(group - geometry.groups().begin())] = static_cast<std::uint16_t>(*joint);
        made.vertices.binds.push_back({ .joint = static_cast<std::uint16_t>(*joint), .matrix = bind.matrix });
        if (bind.joint == standing.joint) {
            standingOn = glm::inverse(bind.matrix);
            held = true;
        }
    }
    const std::uint16_t own = static_cast<std::uint16_t>(joints.of(standing.joint).value_or(0));
    const auto* const weights = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    for (const Index vertex : vertices) {
        std::vector<attachment::Vertices::Influence> shares = weights == nullptr ? std::vector<attachment::Vertices::Influence>()
            : sharesOf((*weights)[vertex], bound);
        const bool free = shares.empty();
        if (free) {
            shares.push_back({ .joint = own, .weight = 1.0F });
            if (!held) {
                made.vertices.binds.push_back({ .joint = own, .matrix = glm::mat3(1.0F) });
                held = true;
            }
        }
        made.vertices.positions.emplace_back(free ? standingOn * at(vertex) : at(vertex));
        made.vertices.influences.push_back(std::move(shares));
    }
    return made;
}

};  // namespace v3d::editor::scene::figure
