/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Matrices.h"

#include <api/type/Transform.h>
#include <pxr/base/gf/matrix4d.h>

#include <cmath>

#include <glm/ext/matrix_double4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_double.hpp>
#include <glm/ext/vector_double3.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/matrix.hpp>

namespace v3d::interchange::usd::internal::skel {

glm::dmat4 toGlm(const pxr::GfMatrix4d& matrix) {
    glm::dmat4 converted(1.0);
    for (glm::length_t column = 0; column < 4; column++) {
        for (glm::length_t row = 0; row < 4; row++) {
            converted[column][row] = matrix[column][row];
        }
    }
    return converted;
}

pxr::GfMatrix4d toUsd(const glm::dmat4& matrix) {
    pxr::GfMatrix4d converted(1.0);
    for (glm::length_t column = 0; column < 4; column++) {
        for (glm::length_t row = 0; row < 4; row++) {
            converted[column][row] = matrix[column][row];
        }
    }
    return converted;
}

glm::dmat4 matrixOf(const v3d::type::Transform& placement) {
    const glm::dmat4 moved = glm::translate(glm::dmat4(1.0), glm::dvec3(placement.position));
    return glm::scale(moved * glm::mat4_cast(glm::normalize(glm::dquat(placement.rotation))), glm::dvec3(placement.scale));
}

bool invertible(const glm::dmat4& matrix) {
    const double determinant = glm::determinant(matrix);
    return std::isfinite(determinant) && determinant != 0.0;
}

};  // namespace v3d::interchange::usd::internal::skel
