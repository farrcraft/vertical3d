/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Round.h"

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <vertical3d/src/scene/deform/Split.h>

#include <cmath>
#include <cstddef>
#include <vector>

#include "Binding.h"
#include "Turning.h"

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform::wrap {

namespace {

/**
 * Two sides of a triangle and its normal, whose length is the square root of that of the sides'
 * cross product. A triangle that grows evenly then grows along its normal too.
 *
 * @param facing 1, or -1 for a surface that is mirrored
 **/
glm::dmat3 frame(const glm::dvec3& first, const glm::dvec3& second, double facing) {
    const glm::dvec3 normal = glm::cross(first, second);
    const double length = glm::length(normal);
    return { first, second, length > 0.0 ? normal * (facing / std::sqrt(length)) : glm::dvec3(0.0) };
}

};  // namespace

/**
 **/
std::vector<Round> roundsOf(const Binding& binding, const v3d::brep::BRep& surface, const std::vector<glm::vec3>& now, bool mirrored) {
    const double facing = mirrored ? -1.0 : 1.0;
    const std::vector<glm::vec3>& rest = binding.rest;
    std::vector<bool> wanted(rest.size(), false);
    for (const Binding::Place& place : binding.places) {
        for (const v3d::brep::Index corner : place.corners) {
            wanted[corner] = true;
        }
    }
    std::vector<Round> rounds(rest.size());
    for (std::size_t vertex = 0; vertex < rest.size(); vertex++) {
        rounds[vertex].still = now[vertex] == rest[vertex];
    }
    std::vector<Turning> sums(rest.size());
    for (v3d::brep::Index id = 0; id < surface.edgeCount(); id++) {
        // the half edge after this one's next ends a corner at the next one's vertex
        const v3d::brep::HalfEdge& edge = *surface.edge(id);
        if (edge.face() == v3d::brep::INVALID_ID) {
            continue;
        }
        const v3d::brep::HalfEdge& next = *surface.edge(edge.next());
        const v3d::brep::Index before = edge.vertex();
        const v3d::brep::Index at = next.vertex();
        const v3d::brep::Index after = surface.edge(next.next())->vertex();
        if (!wanted[at]) {
            continue;
        }
        const glm::dvec3 origin(rest[at]);
        const glm::dmat3 was = frame(glm::dvec3(rest[after]) - origin, glm::dvec3(rest[before]) - origin, 1.0);
        const double area = glm::length(glm::cross(was[0], was[1]));
        if (now[at] == rest[at] && now[before] == rest[before] && now[after] == rest[after] && !mirrored) {
            sums[at].take(glm::dquat(1.0, 0.0, 0.0, 0.0), glm::dmat3(1.0), area);
            continue;
        }
        rounds[at].still = false;
        const glm::dvec3 moved(now[at]);
        const glm::dmat3 is = frame(glm::dvec3(now[after]) - moved, glm::dvec3(now[before]) - moved, facing);
        const glm::dmat3 change = is * glm::inverse(was);
        // a corner with no area does not say how the surface turns
        if (area > 0.0 && finite(glm::dmat4(change))) {
            const Split made = split(change);
            sums[at].take(glm::quat_cast(made.turn), made.stretch, area);
        }
    }
    for (std::size_t vertex = 0; vertex < rest.size(); vertex++) {
        if (!rounds[vertex].still) {
            rounds[vertex].turn = sums[vertex].turn();
            rounds[vertex].stretch = sums[vertex].stretch();
        }
    }
    return rounds;
}

};  // namespace v3d::editor::scene::deform::wrap
