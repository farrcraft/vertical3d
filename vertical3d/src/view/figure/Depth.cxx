/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Depth.h"

#include <api/type/camera/Camera.h>
#include <api/type/camera/Profile.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <numeric>
#include <vector>

#include "Posed.h"

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::view::figure {

namespace {

/**
 * A step toward the eye, against the distance to it or the height of an orthographic view.
 **/
constexpr float STEP = 1e-3F;

};  // namespace

/**
 **/
glm::mat4 toward(const v3d::type::camera::Camera& camera, float steps) {
    const v3d::type::camera::Profile& profile = camera.profile();
    if (camera.orthographic()) {
        return glm::translate(glm::mat4(1.0F), glm::normalize(profile.direction()) * -(steps * STEP * 2.0F * profile.orthoZoom()));
    }
    // what shrinks about the eye keeps its place on the screen
    const glm::mat4 about = glm::translate(glm::mat4(1.0F), profile.eye());
    return glm::translate(glm::scale(about, glm::vec3(1.0F - (steps * STEP))), -profile.eye());
}

/**
 **/
std::vector<std::size_t> backToFront(const std::vector<Posed>& figures, const v3d::type::camera::Camera& camera) {
    const glm::vec3 sight = camera.profile().direction();
    std::vector<std::size_t> order(figures.size());
    std::iota(order.begin(), order.end(), std::size_t{ 0 });
    std::ranges::stable_sort(order, std::greater<>(), [&](std::size_t index) { return glm::dot(glm::vec3(figures[index].world[3]), sight); });
    return order;
}

};  // namespace v3d::editor::view::figure
