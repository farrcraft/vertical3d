/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/light/Shading.h>

#include <cstdint>
#include <vector>

namespace v3d::moya::light::internal {

/** The least share of a light's mean estimate that any of its triangles is weighed by. **/
inline constexpr float kEstimateFloor = 0.01F;

/**
 * What each of count triangles of a shaded mesh light emits, by its chain and its geometry, as the
 * shutter opens at a time. Each triangle's estimate is the mean luminance of what its material
 * emits at four points: its centre, and the point halfway from there to each corner. The
 * material is run there through the shading's texture access, as a hit from along the triangle's
 * normal would shade it. A triangle the surfaces do not place estimates nothing.
 **/
std::vector<float> estimates(const Shading & shading, const kernel::light::Light & light, std::uint32_t count, float time);

/**
 * What each triangle's area is weighed by, from its estimate: the estimate held to at least
 * kEstimateFloor of the mean over the triangles, weighed by their areas. One for every triangle
 * when the mean is zero, so each is weighed by its area alone.
 **/
std::vector<float> weighed(const std::vector<float> & areas, const std::vector<float> & estimates);

};  // namespace v3d::moya::light::internal
