/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Skin.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/weight/Influence.h>

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Blended.h"
#include "Deformer.h"
#include "Kind.h"
#include "Reference.h"
#include "Skinning.h"

#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

namespace {

using v3d::brep::weight::Influences;

/**
 * The weights a skin moves a geometry by, or null when it moves nothing.
 **/
const std::vector<Influences>* weightsOf(const Kind::Given& given) {
    return given.deformer.skinning.binds.empty() ? nullptr : given.geometry.attributes().values<Influences>(v3d::brep::Attributes::WEIGHTS);
}

};  // namespace

/**
 **/
const std::string& Skin::name() const noexcept {
    return name_;
}

/**
 **/
const std::vector<Kind::Setting>& Skin::settings() const noexcept {
    return settings_;
}

/**
 **/
bool Skin::binds() const noexcept {
    return true;
}

/**
 **/
std::vector<Reference> Skin::references(const Deformer& deformer) const {
    std::vector<Reference> made;
    if (deformer.skinning.binds.empty()) {
        return made;
    }
    made.reserve(deformer.skinning.binds.size() + 1);
    made.push_back({});
    for (const Skinning::Bind& bind : deformer.skinning.binds) {
        made.push_back({ .item = bind.joint });
    }
    return made;
}

/**
 **/
void Skin::apply(const Given& given, std::span<glm::vec3> points) const {
    const std::vector<Influences>* const lists = weightsOf(given);
    if (lists == nullptr) {
        return;
    }
    const Blended blended(given, *lists);
    for (std::size_t each = 0; each < points.size(); each++) {
        if (const std::optional<glm::dvec3> moved = blended.from(each, glm::dvec3(points[each]))) {
            points[each] = glm::vec3(*moved);
        }
    }
}

/**
 **/
std::vector<glm::dmat3> Skin::offsets(const Given& given) {
    std::vector<glm::dmat3> made(given.geometry.vertexCount(), glm::dmat3(1.0));
    const std::vector<Influences>* const lists = weightsOf(given);
    if (lists == nullptr) {
        return made;
    }
    const Blended blended(given, *lists);
    for (std::size_t each = 0; each < made.size(); each++) {
        // each joint's motion is affine, and so is what a point's weights make of them
        const std::optional<glm::dvec3> origin = blended.from(each, glm::dvec3(0.0));
        for (glm::length_t axis = 0; origin && axis < 3; axis++) {
            glm::dvec3 along(0.0);
            along[axis] = 1.0;
            made[each][axis] = *blended.from(each, along) - *origin;
        }
    }
    return made;
}

};  // namespace v3d::editor::scene::deform
