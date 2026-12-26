/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <vertical3d/src/scene/item/flat/Joint.h>

#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::command::figure {

/**
 * How much of some points of a mesh a joint moves.
 **/
struct Weighing final {
    std::vector<v3d::brep::Index> points;   /**< the numbers of the mesh's points, from 0 **/
    boost::shared_ptr<scene::item::flat::Joint> joint;
    float weight = 1.0F;                    /**< clamped to 0 to 1, and 0 takes the points from the joint **/
    bool whole = true;                      /**< whether each point's weights are then scaled to sum to one **/
};

};  // namespace v3d::editor::command::figure
