/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/Item.h>

#include <map>
#include <set>
#include <string>

/**
 * The kinds of node a scene's items are evaluated by.
 **/
namespace v3d::editor::scene::node {

/**
 * Makes an item's Pose. An item with no curves shows the values it holds. A keyed one takes each
 * curve's value at the frame, but for the properties an edit is pending on.
 **/
class PoseNode final : public graph::Node {
 public:
    /**
     * An item's curves, each by the path of the property it drives.
     **/
    using Curves = std::map<std::string, v3d::animation::Curve>;

    /**
     * The paths an edit is pending on.
     **/
    using Pending = std::set<std::string>;

    static constexpr const char* OUTPUT = "pose";           /**< the Pose the node makes **/
    static constexpr const char* AUTHORED = "authored";     /**< the Pose the item holds, which every pose reads **/
    static constexpr const char* CURVES = "curves";         /**< the item's Curves, which a keyed pose reads **/
    static constexpr const char* PENDING = "pending";       /**< the item's Pending, which a keyed pose reads **/

    /**
     * @param id the item's id
     * @param keyed whether the item has curves
     **/
    PoseNode(unsigned int id, item::Item::Kind kind, bool keyed);

    graph::Value compute(const graph::Reads& reads) const override;

 private:
    static graph::Declaration declare(unsigned int id, bool keyed);

    item::Item::Kind kind_;
    bool keyed_;
};

};  // namespace v3d::editor::scene::node
