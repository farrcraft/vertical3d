/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Scene.h>

namespace v3d::interchange {

/**
 * Multiply every length a scene holds by a factor, so a scene read in metres can be put into a
 * scene measured in another unit, and one measured in another unit put into metres.
 *
 * The lengths are a mesh's points, its targets' offsets and its keyed points, a node's position,
 * and the translation of a skin's matrices at the bind. They are the values and tangents of a
 * translation, a magnification or a clipping channel, those of a clip among them. They are a
 * curve's points, handles and width, and a camera's clipping planes and orthographic extent. They
 * are a material's transmission depth and subsurface radius, set as a value or a texture, and how
 * far it displaces. They are a figure's, as figure::rescale() scales them, and those of the
 * constraints and their keys, as constraint::rescale() does.
 *
 * A depth or a radius that a pattern gives is kept. Rotations, scales, angles, targets' weights, a
 * NURBS curve's weights and knots, and a light's power are not lengths, and are kept.
 **/
void rescale(Scene* scene, float factor);

};  // namespace v3d::interchange
