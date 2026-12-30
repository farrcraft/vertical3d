/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Binding.h"

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>
#include <api/type/Failure.h>

#include <array>
#include <cstdint>
#include <expected>
#include <vector>

#include "Nearest.h"

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 **/
std::uint64_t numberingOf(const v3d::brep::BRep& mesh) {
    constexpr std::uint64_t START = 14695981039346656037ULL;
    constexpr std::uint64_t PRIME = 1099511628211ULL;
    std::uint64_t hash = START;
    const auto take = [&hash](std::uint32_t number) {
        for (int byte = 0; byte < 4; byte++) {
            hash = (hash ^ ((number >> (byte * 8)) & 0xFFU)) * PRIME;
        }
    };
    take(static_cast<std::uint32_t>(mesh.vertexCount()));
    take(static_cast<std::uint32_t>(mesh.edgeCount()));
    take(static_cast<std::uint32_t>(mesh.faceCount()));
    for (v3d::brep::Index id = 0; id < mesh.edgeCount(); id++) {
        const v3d::brep::HalfEdge& edge = *mesh.edge(id);
        take(edge.vertex());
        take(edge.face());
        take(edge.next());
    }
    return hash;
}

/**
 **/
std::expected<void, v3d::type::Failure> fits(const Binding& binding, const v3d::brep::BRep& mesh, const v3d::brep::BRep& surface) {
    if (binding.places.size() != mesh.vertexCount() || binding.mesh != numberingOf(mesh)) {
        return v3d::type::fail("the vertices or faces of its mesh are not those it was bound with");
    }
    if (binding.rest.size() != surface.vertexCount() || binding.surface != numberingOf(surface)) {
        return v3d::type::fail("the vertices or faces of the mesh it follows are not those it was bound to");
    }
    return {};
}

/**
 **/
std::vector<glm::vec3> placed(const v3d::brep::BRep& geometry, const glm::dmat4& matrix) {
    std::vector<glm::vec3> made;
    made.reserve(geometry.vertexCount());
    for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); vertex++) {
        made.emplace_back(matrix * glm::dvec4(glm::dvec3(geometry.vertex(vertex)->point()), 1.0));
    }
    return made;
}

/**
 **/
std::expected<Binding, v3d::type::Failure> bind(const Binding::Standing& standing) {
    if (standing.points.empty()) {
        return v3d::type::fail("the mesh to bind has no points");
    }
    std::vector<std::array<v3d::brep::Index, 3>> triangles;
    for (v3d::brep::Index face = 0; face < standing.surface.faceCount(); face++) {
        const std::vector<std::array<v3d::brep::Index, 3>> cut = v3d::brep::triangulateFace(standing.surface, face);
        triangles.insert(triangles.end(), cut.begin(), cut.end());
    }
    if (triangles.empty()) {
        return v3d::type::fail("the mesh to follow has no faces");
    }
    Binding made{ .mesh = numberingOf(standing.mesh), .surface = numberingOf(standing.surface),
        .mirrored = glm::determinant(glm::dmat3(standing.matrix)) < 0.0, .rest = placed(standing.surface, standing.matrix) };
    const Nearest nearest(made.rest, triangles);
    made.places.reserve(standing.points.size());
    for (const glm::vec3& point : standing.points) {
        made.places.push_back(nearest.to(point));
    }
    return made;
}

};  // namespace v3d::editor::scene::deform::wrap
