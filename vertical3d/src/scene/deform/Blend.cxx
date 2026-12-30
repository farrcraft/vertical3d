/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Blend.h"

#include <api/brep/BRep.h>

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include "Deformer.h"
#include "Kind.h"
#include "Targets.h"

#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

/**
 **/
const std::string& Blend::name() const noexcept {
    return name_;
}

/**
 **/
const std::vector<Kind::Setting>& Blend::settings() const noexcept {
    return settings_;
}

/**
 **/
bool Blend::blends() const noexcept {
    return true;
}

/**
 **/
void Blend::apply(const Given& given, std::span<glm::vec3> points) const {
    const PerPoint* const offsets = targetNamed(given.geometry.attributes(), given.deformer.target);
    const float weight = given.deformer.numbers.at(WEIGHT);
    if (offsets == nullptr || weight == 0.0F) {
        return;
    }
    const std::size_t count = std::min(points.size(), offsets->size());
    for (std::size_t each = 0; each < count; each++) {
        points[each] += (*offsets)[each] * weight;
    }
}

};  // namespace v3d::editor::scene::deform
