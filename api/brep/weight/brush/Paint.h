/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Assign.h>
#include <api/brep/BRep.h>

#include <vector>

#include "Brush.h"
#include "Coat.h"
#include "Keeping.h"

namespace v3d::brep::weight::brush {

/**
 * Change the weights of the points a stroke reached.
 *
 * Every new weight is made from the weights as they were before the call. A stroke that grows can
 * therefore be painted again from the start each time, on a copy of the mesh it began on.
 *
 * To keep a point whole, its groups that are neither painted nor locked take the difference, in the
 * proportions they had. Where they cannot take all of it, the painted groups do. A point that would
 * be left in no group keeps its weights.
 *
 * To keep the limit, a point leaves the groups with the least weight that are neither painted nor
 * locked. Where the painted and the locked groups are already as many as the limit, the point
 * enters no other painted group.
 *
 * @param mesh the mesh to change
 * @param coats the groups painted, each once, with a share for every vertex of the mesh
 * @param brush what the brush does. Its radius and falloff are in the shares already
 * @param keeping what stays true of each point
 * @return whether a weight changed, or why nothing was. It refuses a setting of the brush out of
 *         its range, a limit of 0, and shares that are not one for each vertex. It also refuses a
 *         group the mesh does not hold, one painted twice, and one that is painted and locked
 **/
[[nodiscard]] Assigned paint(BRep& mesh, const std::vector<Coat>& coats, const Brush& brush, const Keeping& keeping);

};  // namespace v3d::brep::weight::brush
