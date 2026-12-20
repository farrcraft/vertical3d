/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Triangles.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::render {

namespace {

namespace brep = v3d::brep;

/**
 * Whether every face of a mesh is lit by its own normal: none holds a custom normal, and every
 * face is flat, as a mesh with no flat attribute is.
 **/
bool faceted(const brep::BRep& mesh) {
    if (mesh.attributes().find(brep::Attributes::CUSTOM_NORMAL) != nullptr) {
        return false;
    }
    const std::vector<bool>* flat = mesh.attributes().values<bool>(brep::Attributes::FLAT);
    return flat == nullptr || std::ranges::all_of(*flat, [](bool each) { return each; });
}

/**
 * Values given for each corner of each triangle, as one for each point when every corner at a
 * point agrees.
 *
 * @param values one for each entry of the indices
 **/
template <typename T>
Triangles::Varying<T> spread(std::vector<T> values, const std::vector<std::int32_t>& indices, std::size_t points) {
    std::vector<std::optional<T>> atPoint(points);
    for (std::size_t at = 0; at < indices.size(); at++) {
        std::optional<T>& held = atPoint[static_cast<std::size_t>(indices[at])];
        if (held && *held != values[at]) {
            return Triangles::Varying<T>{ .values = std::move(values), .corners = true };
        }
        held = values[at];
    }
    Triangles::Varying<T> made;
    made.values.reserve(points);
    for (const std::optional<T>& held : atPoint) {
        made.values.push_back(held.value_or(T(0.0F)));
    }
    return made;
}

/**
 * The values of a layer on corners for each corner of each triangle.
 **/
template <typename T>
std::vector<T> atCorners(const std::vector<T>& values, const std::vector<brep::Index>& corners) {
    std::vector<T> made;
    made.reserve(corners.size());
    for (const brep::Index corner : corners) {
        made.push_back(values[corner]);
    }
    return made;
}

/** A colour without its alpha. **/
std::vector<glm::vec3> opaque(const std::vector<glm::vec4>& colours) {
    std::vector<glm::vec3> made;
    made.reserve(colours.size());
    for (const glm::vec4& colour : colours) {
        made.emplace_back(colour);
    }
    return made;
}

};  // namespace

Triangles Triangles::of(const brep::BRep& mesh) {
    Triangles made;
    // the half edge each index stands for, which is the corner its values are held on
    std::vector<brep::Index> corners;
    for (brep::Index face = 0; face < mesh.faceCount(); face++) {
        const std::vector<brep::Index> loop = brep::faceLoop(mesh, face);
        for (const std::array<brep::Index, 3>& triangle : brep::triangulateFace(mesh, face)) {
            for (const brep::Index vertex : { triangle[0], triangle[2], triangle[1] }) {
                made.indices.push_back(static_cast<std::int32_t>(vertex));
                corners.push_back(*std::ranges::find_if(loop, [&mesh, vertex](brep::Index edge) { return mesh.edge(edge)->vertex() == vertex; }));
            }
        }
    }
    made.points.reserve(mesh.vertexCount());
    for (brep::Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        made.points.push_back(mesh.vertex(vertex)->point());
    }

    if (!faceted(mesh)) {
        made.normals = spread(atCorners(brep::cornerNormals(mesh), corners), made.indices, made.points.size());
    }
    if (const brep::Layer* uvs = mesh.attributes().first(brep::Domain::Corner, brep::Type::Uv)) {
        made.uvs = spread(atCorners(std::get<std::vector<glm::vec2>>(uvs->values), corners), made.indices, made.points.size());
    }
    const auto colours = std::ranges::find_if(mesh.attributes().layers(), [](const brep::Layer& layer) {
        return layer.type == brep::Type::Color && (layer.domain == brep::Domain::Corner || layer.domain == brep::Domain::Point);
    });
    if (colours != mesh.attributes().layers().end()) {
        const std::vector<glm::vec3> values = opaque(std::get<std::vector<glm::vec4>>(colours->values));
        made.colors = colours->domain == brep::Domain::Point ? Triangles::Varying<glm::vec3>{ .values = values }
                                                                        : spread(atCorners(values, corners), made.indices, made.points.size());
    }
    return made;
}

};  // namespace v3d::editor::render
