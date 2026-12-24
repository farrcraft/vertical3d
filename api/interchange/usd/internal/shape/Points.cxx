/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Points.h"

#include <api/interchange/Mesh.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal::shape {

pxr::GfVec3f toUsd(const glm::vec3& value) {
    return { value.x, value.y, value.z };
}

pxr::VtVec3fArray toUsd(const std::vector<glm::vec3>& values) {
    pxr::VtVec3fArray converted;
    converted.reserve(values.size());
    for (const glm::vec3& value : values) {
        converted.push_back(toUsd(value));
    }
    return converted;
}

std::optional<std::vector<glm::vec3>> onPoints(const Mesh& mesh, const std::vector<glm::vec3>& corners) {
    if (corners.size() != mesh.indices.size()) {
        return std::nullopt;
    }
    std::vector<std::optional<glm::vec3>> points(mesh.points.size());
    for (std::size_t corner = 0; corner < mesh.indices.size(); corner++) {
        std::optional<glm::vec3>& point = points[mesh.indices[corner]];
        if (point && *point != corners[corner]) {
            return std::nullopt;
        }
        point = corners[corner];
    }
    std::vector<glm::vec3> values;
    values.reserve(points.size());
    for (const std::optional<glm::vec3>& point : points) {
        values.push_back(point.value_or(glm::vec3(0.0F)));
    }
    return values;
}

};  // namespace v3d::interchange::usd::internal::shape
