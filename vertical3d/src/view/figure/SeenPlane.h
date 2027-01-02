/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/camera/Camera.h>
#include <api/type/geometry/Plane.h>

#include <array>
#include <optional>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::figure {

/**
 * One figure's plane, seen through a view.
 **/
class SeenPlane final {
 public:
    /**
     * @param camera the view's, with its matrices made, which outlives this
     * @param region the view's, in window pixels
     * @param world puts the figure's plane, z = 0, in the world
     **/
    SeenPlane(const v3d::type::camera::Camera& camera, const glm::vec4& region, const glm::mat4& world);

    /**
     * @return the place under a point of the window, in the figure's space, or nothing when its ray
     *         does not meet the plane
     **/
    std::optional<glm::vec2> at(const glm::vec2& position) const;

    /**
     * @return where a place in the figure's space is in the world
     **/
    glm::vec3 world(const glm::vec2& place) const;

    /**
     * @return how many pixels a place is from a point of the window, or nothing for one behind the
     *         camera
     **/
    std::optional<float> away(const glm::vec2& place, const glm::vec2& position) const;

 private:
    const v3d::type::camera::Camera& camera_;
    glm::mat4 world_;
    glm::mat4 inverse_;
    std::array<int, 4> viewport_;
    v3d::type::geometry::Plane plane_;
};

};  // namespace v3d::editor::view::figure
