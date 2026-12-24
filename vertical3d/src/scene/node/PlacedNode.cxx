/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PlacedNode.h"

#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/Properties.h>

#include "PoseNode.h"

namespace v3d::editor::scene::node {

/**
 **/
PlacedNode::PlacedNode(const Link& link) : Node(declare(link)) {
}

/**
 **/
graph::Declaration PlacedNode::declare(const Link& link) {
    graph::Declaration declaration{ .output = { .item = link.item, .value = OUTPUT }, .inputs = { { .from = { .item = link.item, .value = PoseNode::OUTPUT } } } };
    if (link.parent != 0) {
        declaration.inputs.push_back({ .from = { .item = link.parent, .value = OUTPUT } });
    }
    return declaration;
}

/**
 **/
graph::Value PlacedNode::compute(const graph::Reads& reads) const {
    evaluation::Placed placed;
    if (declaration().inputs.size() > 1) {
        placed.parent = reads.get<evaluation::Placed>(1).world;
    }
    placed.local = reads.get<Pose>(0).placement.matrix();
    placed.world = placed.parent * placed.local;
    return graph::Value::of(placed);
}

};  // namespace v3d::editor::scene::node
