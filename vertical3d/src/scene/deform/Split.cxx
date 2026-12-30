/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Split.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

namespace {

/**
 * The three square axes along which a symmetric matrix only scales, by Jacobi's method.
 **/
glm::dmat3 axesOf(glm::dmat3 matrix) {
    constexpr int SWEEPS = 32;      // a few are enough, and this bounds a matrix that never settles
    constexpr double SETTLED = 1e-15;
    constexpr std::array<std::pair<int, int>, 3> PLANES = { { { 0, 1 }, { 0, 2 }, { 1, 2 } } };
    glm::dmat3 axes(1.0);
    for (int sweep = 0; sweep < SWEEPS; sweep++) {
        const double off = std::abs(matrix[0][1]) + std::abs(matrix[0][2]) + std::abs(matrix[1][2]);
        if (off <= SETTLED * (matrix[0][0] + matrix[1][1] + matrix[2][2])) {
            break;
        }
        for (const auto& [first, second] : PLANES) {
            if (matrix[first][second] == 0.0) {
                continue;
            }
            const double slope = (matrix[second][second] - matrix[first][first]) / (2.0 * matrix[first][second]);
            const double tangent = std::copysign(1.0, slope) / (std::abs(slope) + std::sqrt((slope * slope) + 1.0));
            const double cosine = 1.0 / std::sqrt((tangent * tangent) + 1.0);
            glm::dmat3 turn(1.0);
            turn[first][first] = cosine;
            turn[second][second] = cosine;
            turn[second][first] = tangent * cosine;
            turn[first][second] = -tangent * cosine;
            matrix = glm::transpose(turn) * matrix * turn;
            axes = axes * turn;
        }
    }
    return axes;
}

};  // namespace

/**
 **/
Split split(const glm::dmat3& matrix) {
    const glm::dmat3 whole = glm::determinant(matrix) < 0.0 ? -matrix : matrix;
    const glm::dmat3 axes = axesOf(glm::transpose(whole) * whole);
    std::array<glm::dvec3, 3> from = { axes[0], axes[1], axes[2] };
    std::ranges::sort(from, std::ranges::greater{}, [&whole](const glm::dvec3& axis) { return glm::length(whole * axis); });
    from[2] = glm::cross(from[0], from[1]);

    const double longest = glm::length(whole * from[0]);
    if (longest == 0.0) {
        return { .stretch = matrix };
    }
    constexpr double FLAT = 1e-9;   // an axis this much shorter than the longest has no direction
    const glm::dvec3 first = whole * from[0] / longest;
    glm::dvec3 second = whole * from[1];
    second -= first * glm::dot(first, second);
    if (glm::length(second) <= FLAT * longest) {
        second = glm::cross(first, std::abs(first.x) < 0.5 ? glm::dvec3(1.0, 0.0, 0.0) : glm::dvec3(0.0, 1.0, 0.0));
    }
    second = glm::normalize(second);
    const glm::dmat3 turn = glm::dmat3(first, second, glm::cross(first, second)) * glm::transpose(glm::dmat3(from[0], from[1], from[2]));
    return { .turn = turn, .stretch = glm::transpose(turn) * matrix };
}

/**
 **/
glm::dvec3 undone(const glm::dmat3& matrix, const glm::dvec3& made, double flat) {
    const glm::dmat3 axes = axesOf(glm::transpose(matrix) * matrix);
    glm::dvec3 found(0.0);
    for (glm::length_t axis = 0; axis < 3; axis++) {
        // what the matrix makes of the axes is square too, so each gives its own part
        const glm::dvec3 image = matrix * axes[axis];
        const double length = glm::length(image);
        if (length >= flat) {
            found += axes[axis] * (glm::dot(image, made) / (length * length));
        }
    }
    return found;
}

/**
 **/
bool finite(const glm::dmat4& matrix) noexcept {
    for (int column = 0; column < 4; column++) {
        for (int row = 0; row < 4; row++) {
            if (!std::isfinite(matrix[column][row])) {
                return false;
            }
        }
    }
    return true;
}

};  // namespace v3d::editor::scene::deform
