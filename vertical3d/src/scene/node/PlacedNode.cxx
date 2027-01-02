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
#include "SolveNode.h"

#include <cstddef>

namespace v3d::editor::scene::node {

/**
 **/
PlacedNode::PlacedNode(const Link& link) : Node(declare(link)), link_(link) {
}

/**
 **/
graph::Declaration PlacedNode::declare(const Link& link) {
    graph::Declaration declaration{ .output = { .item = link.item, .value = OUTPUT }, .inputs = { { .from = { .item = link.item, .value = PoseNode::OUTPUT } } } };
    if (link.parent != 0) {
        declaration.inputs.push_back({ .from = { .item = link.parent, .value = OUTPUT } });
    }
    if (link.solve != 0) {
        declaration.inputs.push_back({ .from = { .item = link.solve, .value = SolveNode::OUTPUT } });
    }
    return declaration;
}

/**
 **/
graph::Value PlacedNode::compute(const graph::Reads& reads) const {
    const evaluation::Placed* const above = link_.parent != 0 ? &reads.get<evaluation::Placed>(1) : nullptr;
    evaluation::Placed made = evaluation::under(reads.get<Pose>(0), above);
    if (link_.solve != 0) {
        const std::size_t input = link_.parent != 0 ? 2 : 1;
        const SolveNode::Places& places = reads.get<SolveNode::Places>(input);
        if (const auto found = places.find(link_.item); found != places.end()) {
            made.local = found->second.local;
            made.world = found->second.world;
            made.solved = found->second.stands;
        }
    }
    return graph::Value::of(made);
}

};  // namespace v3d::editor::scene::node
