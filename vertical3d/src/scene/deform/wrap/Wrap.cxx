/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Wrap.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/item/Item.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Binding.h"
#include "Round.h"
#include "Turning.h"

#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform::wrap {

/**
 **/
const std::string& Wrap::name() const noexcept {
    return name_;
}

/**
 **/
const std::vector<Kind::Setting>& Wrap::settings() const noexcept {
    return settings_;
}

/**
 **/
std::optional<item::Item::Kind> Wrap::refers() const noexcept {
    return item::Item::Kind::Mesh;
}

/**
 **/
bool Wrap::wraps() const noexcept {
    return true;
}

/**
 **/
std::vector<Reference> Wrap::references(const Deformer& deformer) const {
    if (deformer.item == 0 || !deformer.binding) {
        return {};
    }
    return { {}, { .item = deformer.item }, { .item = deformer.item, .result = Reference::Result::Shape } };
}

/**
 **/
void Wrap::apply(const Given& given, std::span<glm::vec3> points) const {
    if (given.found.size() < 3 || !given.deformer.binding) {
        return;
    }
    const Binding& binding = *given.deformer.binding;
    const glm::mat4* const mesh = given.found[0].world;
    const glm::mat4* const world = given.found[1].world;
    const v3d::brep::BRep* const surface = given.found[2].shape;
    if (mesh == nullptr || world == nullptr || surface == nullptr || !fits(binding, given.geometry, *surface)) {
        return;
    }
    const glm::dmat4 matrix = glm::inverse(glm::dmat4(*mesh)) * glm::dmat4(*world);
    if (!finite(matrix)) {
        return;
    }
    const std::vector<glm::vec3> now = placed(*surface, matrix);
    const bool turned = (glm::determinant(glm::dmat3(matrix)) < 0.0) != binding.mirrored;
    if (!turned && now == binding.rest) {
        return;
    }
    const std::vector<Round> rounds = roundsOf(binding, *surface, now, turned);
    for (std::size_t each = 0; each < points.size(); each++) {
        const Binding::Place& place = binding.places[each];
        glm::dvec3 from(0.0);
        glm::dvec3 to(0.0);
        Turning turning;
        bool still = true;
        for (std::size_t corner = 0; corner < place.corners.size(); corner++) {
            const double share = place.shares[corner];
            if (share <= 0.0) {
                continue;
            }
            const v3d::brep::Index vertex = place.corners[corner];
            from += glm::dvec3(binding.rest[vertex]) * share;
            to += glm::dvec3(now[vertex]) * share;
            turning.take(rounds[vertex].turn, rounds[vertex].stretch, share);
            still = still && rounds[vertex].still;
        }
        if (!still) {
            points[each] = glm::vec3(to + (turning.turn() * (turning.stretch() * (glm::dvec3(points[each]) - from))));
        }
    }
}

};  // namespace v3d::editor::scene::deform::wrap
