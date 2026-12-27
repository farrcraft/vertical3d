/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::deform {

/**
 * A matrix taken apart into a stretch, and the turn that comes after it.
 **/
struct Split final {
    glm::dmat3 turn{ 1.0 };
    glm::dmat3 stretch{ 1.0 };
};

/**
 * Split a matrix. One that mirrors has a stretch that is negative along every axis. One squashed
 * flat has a turn that fits the axes it keeps.
 **/
Split split(const glm::dmat3& matrix);

/**
 * @return whether every number of a matrix is finite. One that cannot be inverted gives an inverse
 *         that is not
 **/
bool finite(const glm::dmat4& matrix) noexcept;

};  // namespace v3d::editor::scene::deform
