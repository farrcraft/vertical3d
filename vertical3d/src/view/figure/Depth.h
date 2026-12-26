/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/camera/Camera.h>

#include <cstddef>
#include <vector>

#include "Posed.h"

#include <glm/mat4x4.hpp>

namespace v3d::editor::view::figure {

/**
 * How many steps toward the eye a figure's parts are drawn, so that they cover a mesh or a grid
 * line lying in the figure's plane.
 **/
constexpr float PARTS = 1.0F;

/**
 * How many steps what is drawn over the parts is: the figure's bones, its glyph and the outline of
 * what is selected.
 **/
constexpr float OVER_PARTS = 2.0F;

/**
 * A move of the world toward a camera's eye, a small step at a time. Everything stays where it is
 * on the screen, and only its depth is less.
 *
 * A step is a thousandth of the distance to the eye in a perspective view, and of the height
 * shown in an orthographic one. That is about the size of a pixel, so a line lying in a plane
 * stays over the plane however far the plane is turned.
 **/
glm::mat4 toward(const v3d::type::camera::Camera& camera, float steps);

/**
 * The order a camera sees figures in, by how far away the origin of each is. Those as far away as
 * each other keep their order.
 *
 * @return an index into the figures for each, the farthest first
 **/
std::vector<std::size_t> backToFront(const std::vector<Posed>& figures, const v3d::type::camera::Camera& camera);

};  // namespace v3d::editor::view::figure
