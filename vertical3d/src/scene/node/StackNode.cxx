/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "StackNode.h"

#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

#include "PoseNode.h"

namespace v3d::editor::scene::node {

/**
 **/
StackNode::StackNode(unsigned int id, bool keyed) : Node(declare(id, keyed)), keyed_(keyed) {
}

/**
 **/
graph::Declaration StackNode::declare(unsigned int id, bool keyed) {
    graph::Declaration declaration{ .output = { .item = id, .value = OUTPUT }, .inputs = { { .from = { .item = id, .value = AUTHORED } } }, .frame = keyed };
    if (keyed) {
        declaration.inputs.push_back({ .from = { .item = id, .value = CURVES } });
        declaration.inputs.push_back({ .from = { .item = id, .value = PENDING } });
    }
    return declaration;
}

/**
 **/
graph::Value StackNode::compute(const graph::Reads& reads) const {
    deform::Stack stack = reads.get<deform::Stack>(0);
    if (!keyed_) {
        return graph::Value::of(stack);
    }
    const PoseNode::Pending& pending = reads.get<PoseNode::Pending>(2);
    for (const auto& [path, curve] : reads.get<PoseNode::Curves>(1)) {
        if (!pending.contains(path)) {
            stack.set(path, curve.sample(reads.frame()));
        }
    }
    // each key is in range, but a curve can pass its keys between them
    return graph::Value::of(stack.clamped());
}

};  // namespace v3d::editor::scene::node
