/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reflection.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/internal/Surface.h>
#include <api/type/Failure.h>
#include <api/type/geometry/AABBox.h>
#include <api/type/geometry/Plane.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::brep::weight::brush {

/**
 **/
Reflection::Reflection(std::vector<std::vector<Attributes::Weight>> matches) :
    matches_(std::move(matches)) {
}

/**
 **/
std::expected<Reflection, v3d::type::Failure> Reflection::of(const BRep& mesh, const v3d::type::geometry::Plane& plane) {
    const glm::vec3 normal = plane.normal();
    const float square = glm::dot(normal, normal);
    if (!(square > 0.0F)) {
        return v3d::type::fail("the mirror plane has no normal");
    }
    const weight::internal::Surface surface(mesh);
    if (surface.empty()) {
        return v3d::type::fail("the mesh has no face to mirror a stroke on");
    }
    const v3d::type::geometry::AABBox bound = mesh.bound();
    const glm::vec3 size = bound.max() - bound.min();
    const float near = std::max({ size.x, size.y, size.z }) * NEAR;

    std::vector<std::vector<Attributes::Weight>> matches(mesh.vertexCount());
    for (std::size_t vertex = 0; vertex < matches.size(); vertex++) {
        const glm::vec3 position = mesh.vertex(static_cast<Index>(vertex))->point();
        const glm::vec3 image = position - normal * (2.0F * plane.signedDistance(position) / square);
        std::vector<Attributes::Weight> found = surface.nearest(image);
        glm::vec3 place(0.0F);
        for (const Attributes::Weight& corner : found) {
            place += surface.positions()[corner.part] * corner.weight;
        }
        if (glm::distance(place, image) <= near) {
            matches[vertex] = std::move(found);
        }
    }
    return Reflection(std::move(matches));
}

/**
 **/
std::vector<float> Reflection::across(const std::vector<float>& shares) const {
    std::vector<float> made(matches_.size(), 0.0F);
    for (std::size_t vertex = 0; vertex < matches_.size(); vertex++) {
        for (const Attributes::Weight& corner : matches_[vertex]) {
            made[vertex] += corner.part < shares.size() ? shares[corner.part] * corner.weight : 0.0F;
        }
        made[vertex] = std::min(made[vertex], 1.0F);
    }
    return made;
}

};  // namespace v3d::brep::weight::brush
