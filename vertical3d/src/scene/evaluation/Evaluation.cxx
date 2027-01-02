/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Evaluation.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Properties.h>

#include "Placed.h"
#include "Shape.h"

#include <glm/ext/matrix_transform.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::evaluation {

/**
 **/
Placed Evaluation::placed(unsigned int id) const {
    const auto found = placed_.find(id);
    if (found != placed_.end()) {
        return found->second;
    }
    return base_ ? base_->placed(id) : Placed();
}

/**
 **/
void Evaluation::place(unsigned int id, const Placed& placed) {
    placed_[id] = placed;
}

/**
 **/
Pose Evaluation::pose(const item::Item& item) const {
    const auto found = poses_.find(item.id());
    if (found != poses_.end()) {
        return found->second;
    }
    return base_ ? base_->pose(item) : scene::pose(item);
}

/**
 **/
void Evaluation::pose(unsigned int id, const Pose& pose) {
    poses_[id] = pose;
}

/**
 **/
v3d::type::Transform Evaluation::stands(const item::Item& item) const {
    const Placed found = placed(item.id());
    return found.solved ? *found.solved : pose(item).stands();
}

/**
 **/
Shape Evaluation::shape(const item::Mesh& mesh) const {
    const auto found = shapes_.find(mesh.id());
    if (found != shapes_.end()) {
        return found->second;
    }
    if (base_) {
        return base_->shape(mesh);
    }
    return { .geometry = mesh.geometry(), .source = { .geometry = mesh.geometry() }, .revision = mesh.geometry()->changes() };
}

/**
 **/
void Evaluation::shape(unsigned int id, const Shape& shape) {
    shapes_[id] = shape;
}

/**
 **/
glm::quat orientation(const glm::mat4& matrix) {
    const glm::vec3 x = glm::normalize(glm::vec3(matrix[0]));
    const glm::vec3 along = glm::vec3(matrix[1]);
    const glm::vec3 y = glm::normalize(along - (glm::dot(along, x) * x));
    const glm::vec3 z = glm::cross(x, y);
    return glm::normalize(glm::quat_cast(glm::mat3(x, y, z)));
}

/**
 **/
glm::mat4 withoutScale(const glm::mat4& matrix) {
    return glm::translate(glm::mat4(1.0F), glm::vec3(matrix[3])) * glm::mat4_cast(orientation(matrix));
}

/**
 **/
v3d::type::Transform placement(const glm::mat4& matrix) {
    v3d::type::Transform taken;
    taken.position = glm::vec3(matrix[3]);
    taken.rotation = orientation(matrix);
    const glm::mat3 stretch = glm::transpose(glm::mat3_cast(taken.rotation)) * glm::mat3(matrix);
    taken.scale = glm::vec3(stretch[0][0], stretch[1][1], stretch[2][2]);
    return taken;
}

};  // namespace v3d::editor::scene::evaluation
