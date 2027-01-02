/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Shape.h"

#include <api/brep/Index.h>

#include <vector>

#include <glm/vec2.hpp>

namespace v3d::brep::flat {

/**
 **/
Shape Shape::of(const std::vector<std::vector<glm::vec2>>& outlines) {
    Shape shape;
    for (const std::vector<glm::vec2>& outline : outlines) {
        std::vector<Index>& loop = shape.outlines.emplace_back();
        loop.reserve(outline.size());
        for (const glm::vec2& point : outline) {
            loop.push_back(static_cast<Index>(shape.points.size()));
            shape.points.push_back(point);
        }
    }
    return shape;
}

};  // namespace v3d::brep::flat
