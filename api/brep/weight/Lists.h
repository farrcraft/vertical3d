/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>

#include <cstddef>
#include <vector>

#include "Influence.h"

namespace v3d::brep::weight {

/**
 * A point's weights, each divided by their sum, so that they sum to one. A point in no group stays
 * in none.
 **/
Influences normalized(const Influences& influences);

/**
 * The influences of a point with the most weight, in group order and with their weights unchanged.
 * Of influences that tie, the one of the earlier group is kept.
 *
 * @param influences the point's groups and weights
 * @param count how many to keep at most
 **/
Influences largest(const Influences& influences, std::size_t count);

/**
 * The weights of a point made from others. It is in every group any of them is in. Its weight there
 * is the sum of theirs, each times that point's share. A point that is not in a group counts as 0,
 * and a sum above 1 is held at 1.
 *
 * @param held each point's groups and weights
 * @param from the points it is made from, each a place in held, and their shares
 **/
Influences mixed(const std::vector<Influences>& held, const std::vector<Attributes::Weight>& from);

};  // namespace v3d::brep::weight
