/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

namespace v3d::editor::scene::node {

/**
 * Makes an item's Placed: where its pose stands, as a matrix in the space of its parent, or of the
 * world when it has none.
 **/
class PlacedNode final : public graph::Node {
 public:
    /**
     * An item and the one it is beneath, each by its id.
     **/
    struct Link final {
        unsigned int item;
        unsigned int parent = 0;    /**< or 0 for an item with no parent **/
    };

    static constexpr const char* OUTPUT = "placed";     /**< the Placed the node makes **/

    explicit PlacedNode(const Link& link);

    graph::Value compute(const graph::Reads& reads) const override;

 private:
    static graph::Declaration declare(const Link& link);
};

};  // namespace v3d::editor::scene::node
