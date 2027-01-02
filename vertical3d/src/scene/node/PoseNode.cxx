/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "PoseNode.h"

#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <map>
#include <string>

namespace v3d::editor::scene::node {

/**
 **/
PoseNode::PoseNode(unsigned int id, item::Item::Kind kind, bool keyed) : Node(declare(id, keyed)), kind_(kind), keyed_(keyed) {
}

/**
 **/
graph::Declaration PoseNode::declare(unsigned int id, bool keyed) {
    graph::Declaration declaration{ .output = { .item = id, .value = OUTPUT }, .inputs = { { .from = { .item = id, .value = AUTHORED } } }, .frame = keyed };
    if (keyed) {
        declaration.inputs.push_back({ .from = { .item = id, .value = CURVES } });
        declaration.inputs.push_back({ .from = { .item = id, .value = PENDING } });
    }
    return declaration;
}

/**
 **/
graph::Value PoseNode::compute(const graph::Reads& reads) const {
    const Pose& authored = reads.get<Pose>(0);
    if (!keyed_) {
        return graph::Value::of(authored);
    }
    const Pending& pending = reads.get<Pending>(2);
    std::map<std::string, float> values;
    for (const auto& [path, curve] : reads.get<Curves>(1)) {
        if (!pending.contains(path)) {
            values[path] = curve.sample(reads.frame());
        }
    }
    // each key is valid, but curves keyed at different frames can cross between them
    Pose pose = posed(kind_, authored, values);
    pose.lens = pose.lens.clamped();
    pose.emission = pose.emission.clamped();
    pose.constraints = clamped(pose.constraints);
    return graph::Value::of(pose);
}

};  // namespace v3d::editor::scene::node
