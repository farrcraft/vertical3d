/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <glm/mat2x2.hpp>
#include <glm/vec2.hpp>

namespace v3d::moya::kernel::integrate::manifold {

/**
 * One interface's constraint and its derivatives. value is the half vector of the two directions
 * the interface joins, weighed by the indices on each side, less its part along the shading
 * normal, in the interface's two directions across its surface. It is zero where the interface
 * refracts one direction into the other. before, own and after are its derivatives by a move of
 * the interface before, this one and the one after, across each one's surface. ending is its
 * derivative by a move of the end, the last interface's alone.
 **/
struct Row {
    glm::vec2 value { 0.0F };
    glm::mat2 before { 0.0F };
    glm::mat2 own { 0.0F };
    glm::mat2 after { 0.0F };
    glm::mat2 ending { 0.0F };
};

};  // namespace v3d::moya::kernel::integrate::manifold
