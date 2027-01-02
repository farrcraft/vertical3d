/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/item/flat/Attachment.h>

#include <optional>

#include <glm/mat3x3.hpp>

namespace v3d::editor::scene::exchange::painted::again {

/**
 * From where a point is on the image of a region or a mesh to where it is on the slot's joint. The
 * image reaches from 0 to 1 with y running up.
 *
 * The points of a mesh can lie anywhere, so its matrix is the one that comes nearest to them all.
 *
 * @return the matrix, or nothing for an attachment of another kind, or one that covers no area
 **/
std::optional<glm::mat3> coverOf(const item::flat::Attachment& attachment);

/**
 * Put a shape somewhere else. A region has no shear, so one that would need it keeps the direction
 * of its x axis and its area.
 *
 * @param shape a region with no angle and a scale of 1, or a mesh, whose geometry is changed
 * @param by a matrix that can be undone
 **/
void moveBy(const glm::mat3& by, item::flat::Attachment::Shape* shape);

};  // namespace v3d::editor::scene::exchange::painted::again
