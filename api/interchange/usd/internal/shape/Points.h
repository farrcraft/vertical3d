/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Mesh.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/base/vt/types.h>

#include <optional>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal::shape {

pxr::GfVec3f toUsd(const glm::vec3& value);

pxr::VtVec3fArray toUsd(const std::vector<glm::vec3>& values);

/**
 * Values on a mesh's corners moved onto its points, or nothing when two corners at a point hold
 * different ones, or there is not one value for each corner.
 **/
std::optional<std::vector<glm::vec3>> onPoints(const Mesh& mesh, const std::vector<glm::vec3>& corners);

};  // namespace v3d::interchange::usd::internal::shape
