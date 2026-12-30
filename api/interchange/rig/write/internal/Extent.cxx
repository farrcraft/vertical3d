/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Extent.h"

#include <limits>
#include <vector>

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vector_relational.hpp>

namespace v3d::interchange::rig::write::internal {

namespace {

// how far a uv may be past the image's edge and still be on it, as the reader takes it
constexpr float TOLERANCE = 1e-4F;

};  // namespace

Extent Extent::spanned(const std::vector<glm::vec2>& uvs) {
    Extent span{ .min = glm::vec2(std::numeric_limits<float>::max()), .max = glm::vec2(std::numeric_limits<float>::lowest()) };
    for (const glm::vec2& uv : uvs) {
        span.min = glm::min(span.min, uv);
        span.max = glm::max(span.max, uv);
    }
    return span;
}

Extent Extent::reached(const std::vector<glm::vec2>& uvs) {
    const Extent span = spanned(uvs);
    const bool within = glm::all(glm::greaterThanEqual(span.min, glm::vec2(-TOLERANCE))) && glm::all(glm::lessThanEqual(span.max, glm::vec2(1.0F + TOLERANCE)));
    return within ? Extent{} : Extent{ .min = glm::min(span.min, glm::vec2(0.0F)), .max = glm::max(span.max, glm::vec2(1.0F)) };
}

bool Extent::sized() const {
    return glm::all(glm::lessThan(min, max));
}

glm::vec2 Extent::at(glm::vec2 uv) const {
    return (min * (1.0F - uv)) + (max * uv);
}

glm::vec2 Extent::across(glm::vec2 place) const {
    return (place - min) / (max - min);
}

};  // namespace v3d::interchange::rig::write::internal
