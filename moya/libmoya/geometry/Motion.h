/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/scene/Samples.h>
#include <moya/libmoya/scene/Scene.h>

#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::moya::geometry {

/**
 * A transformation decomposed at a time: its translation, a rotation, and an upper triangular
 * matrix that holds its scale and shear, the form HIP RT's and OptiX's frames take. The rotation's
 * first axis lies along the linear part's first column, and its second in the plane of the first
 * two columns. A linear part that mirrors keeps a rotation, and the last element of its scale's
 * diagonal is negative. A column with no direction of its own takes any axis at right angles to
 * those before it.
 **/
kernel::geometry::Key decompose(const glm::mat4 & transform, float time);

/**
 * The keys of a transformation sampled over the shutter, one at each of its times. Each rotation
 * is the one of its sign nearer the rotation before it, so that each is interpolated the shortest
 * way.
 **/
std::vector<kernel::geometry::Key> keys(const scene::Samples & samples);

};  // namespace v3d::moya::geometry
