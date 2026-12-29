/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>

#include <array>
#include <cstdint>
#include <expected>
#include <span>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

/**
 * The deformer that has a mesh follow the surface of another, and what binds the two.
 **/
namespace v3d::editor::scene::deform::wrap {

/**
 * Where each point of a mesh is on the surface of another, and what that surface was when the two
 * were bound. It never changes once it is made, so the deformers that hold one share it.
 **/
struct Binding final {
    /**
     * A place on the surface: a triangle of its vertices and the share of each, which sum to one.
     **/
    struct Place final {
        std::array<v3d::brep::Index, 3> corners{};
        std::array<float, 3> shares{};

        bool operator==(const Place& other) const = default;
    };

    /**
     * A mesh and the surface it is to be bound to, as both stand.
     **/
    struct Standing final {
        const v3d::brep::BRep& mesh;
        std::span<const glm::vec3> points;      /**< where each point of the mesh is, in its own space **/
        const v3d::brep::BRep& surface;
        glm::dmat4 matrix;                      /**< from the surface's space to the mesh's **/
    };

    std::uint64_t mesh = 0;             /**< the numberingOf() the mesh that is bound **/
    std::uint64_t surface = 0;          /**< the numberingOf() the mesh it is bound to **/
    bool mirrored = false;              /**< whether the bind's matrix from the surface's space to the mesh's mirrored **/
    std::vector<glm::vec3> rest{};      /**< where each vertex of the surface was, in the space of the mesh that is bound **/
    std::vector<Place> places{};        /**< the place nearest to each point of the mesh that is bound **/

    bool operator==(const Binding& other) const = default;
};

/**
 * A number for how a mesh is numbered: which vertices each of its faces has, and in what order.
 * It does not depend on where the vertices are. Two meshes that are numbered alike have one number,
 * and two that are not almost never do.
 *
 * It is the 64 bit FNV-1a hash of 32 bit little-endian integers: how many vertices, half edges and
 * faces there are, then the vertex, the face and the next of each half edge. A document holds it.
 **/
std::uint64_t numberingOf(const v3d::brep::BRep& mesh);

/**
 * Whether two meshes are numbered as they were when they were bound.
 *
 * @param mesh the mesh that is bound
 * @param surface the mesh it is bound to
 * @return nothing, or which of the two is not
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> fits(const Binding& binding, const v3d::brep::BRep& mesh, const v3d::brep::BRep& surface);

/**
 * Where each vertex of a geometry is in another space.
 **/
std::vector<glm::vec3> placed(const v3d::brep::BRep& geometry, const glm::dmat4& matrix);

/**
 * Bind each point of a mesh to the place on a surface nearest to it.
 *
 * @return the binding, or why there is none: the mesh has no points or the surface no faces
 **/
[[nodiscard]] std::expected<Binding, v3d::type::Failure> bind(const Binding::Standing& standing);

};  // namespace v3d::editor::scene::deform::wrap
