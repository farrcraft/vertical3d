/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Lattice.h"

#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>

#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Deformer.h"
#include "Kind.h"
#include "Reference.h"
#include "Split.h"

#include <glm/common.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <glm/vector_relational.hpp>

namespace v3d::editor::scene::deform {

namespace {

/**
 * How far from its middle a side of the box is, and how far past the side a point still counts as
 * inside. A mesh the box was fitted round has points on its sides, which rounding can put just past
 * them.
 **/
constexpr double SIDE = 0.5;
constexpr double SLACK = 1e-5;

};  // namespace

/**
 **/
const std::string& Lattice::name() const noexcept {
    return name_;
}

/**
 **/
const std::vector<Kind::Setting>& Lattice::settings() const noexcept {
    return settings_;
}

/**
 **/
std::optional<item::Item::Kind> Lattice::refers() const noexcept {
    return item::Item::Kind::Lattice;
}

/**
 **/
std::vector<Reference> Lattice::references(const Deformer& deformer) const {
    if (deformer.item == 0) {
        return {};
    }
    return { {}, { .item = deformer.item }, { .item = deformer.item, .result = Reference::Result::Cage } };
}

/**
 **/
void Lattice::apply(const Given& given, std::span<glm::vec3> points) const {
    if (given.found.size() < 3) {
        return;
    }
    const glm::mat4* const mesh = given.found[0].world;
    const glm::mat4* const lattice = given.found[1].world;
    const item::lattice::Cage* const cage = given.found[2].cage;
    if (mesh == nullptr || lattice == nullptr || cage == nullptr || cage->resting()) {
        return;
    }
    const glm::dmat4 into = glm::inverse(glm::dmat4(*lattice)) * glm::dmat4(*mesh);
    const glm::dmat4 back = glm::inverse(into);
    if (!finite(into) || !finite(back)) {
        return;
    }
    const glm::dmat3 turned(back);
    for (glm::vec3& point : points) {
        const glm::dvec3 place(into * glm::dvec4(glm::dvec3(point), 1.0));
        if (!glm::all(glm::lessThanEqual(glm::abs(place), glm::dvec3(SIDE + SLACK)))) {
            continue;
        }
        const glm::dvec3 moved = cage->displacement(place);
        if (moved != glm::dvec3(0.0)) {
            point = glm::vec3(glm::dvec3(point) + (turned * moved));
        }
    }
}

};  // namespace v3d::editor::scene::deform
