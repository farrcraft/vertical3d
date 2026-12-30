/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <vector>

#include "Mesh.h"

#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * @return whether a bind's matrix moves points within the plane and can be undone
 **/
bool placing(const glm::mat3& matrix);

/**
 * The matrix that undoes one placing() takes. Its last row is exact, which rounding takes from a
 * general inverse, so placing() takes it too.
 **/
glm::mat3 undone(const glm::mat3& matrix);

/**
 * Whether each bind is of a group the geometry has, with one joint for a group, one group for a
 * joint and a matrix that can be used.
 *
 * @return nothing, or a failure that says what is wrong, to follow the name of what is bound
 **/
[[nodiscard]] std::expected<void, v3d::type::Failure> checkBinds(const std::vector<Mesh::Bind>& binds, const std::vector<std::string>& groups);

};  // namespace v3d::editor::scene::item::flat
