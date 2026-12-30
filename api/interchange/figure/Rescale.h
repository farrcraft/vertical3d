/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/figure/Figure.h>

namespace v3d::interchange::figure {

/**
 * Multiply every length of a figure by a factor.
 *
 * The lengths are the joints' translations and lengths, and the points, offsets, binds, sizes and
 * places of the attachments. They are the curve lengths of a path, and the keys of a translation.
 * They are the numbers of a constraint that are lengths, set up or keyed, among them a spring's
 * wind, gravity and limit. Those of a kind of constraint a game wrote itself are not known, and are
 * kept.
 *
 * A figure's images, its angles, its scales and its deform weights are kept.
 **/
void rescale(Figure* figure, float factor);

};  // namespace v3d::interchange::figure
