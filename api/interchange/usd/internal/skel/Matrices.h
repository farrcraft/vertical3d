/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Transform.h>
#include <pxr/base/gf/matrix4d.h>

#include <glm/ext/matrix_double4x4.hpp>

/**
 * How a scene's skins and the nodes they name are held by a stage as UsdSkel's skeletons, and
 * read from them.
 **/
namespace v3d::interchange::usd::internal::skel {

/**
 * A GfMatrix4d is row major and turns a row vector, so its rows are glm's columns, and the
 * elements copy across in place.
 **/
glm::dmat4 toGlm(const pxr::GfMatrix4d& matrix);
pxr::GfMatrix4d toUsd(const glm::dmat4& matrix);

/**
 * The matrix of a placement, worked out in doubles.
 **/
glm::dmat4 matrixOf(const v3d::type::Transform& placement);

/**
 * @return whether a matrix has an inverse
 **/
bool invertible(const glm::dmat4& matrix);

};  // namespace v3d::interchange::usd::internal::skel
