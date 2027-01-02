/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "SolveNode.h"

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/constraint/Kind.h>
#include <vertical3d/src/scene/deform/Split.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/Properties.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "PlacedNode.h"
#include "PoseNode.h"
#include "Standing.h"

#include <boost/make_shared.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::scene::node {

namespace {

/**
 * Where a joint was put, from what the engine solved.
 * @param own its local matrix before that, which it keeps beneath a parent scaled to nothing
 **/
SolveNode::Place placeOf(const v3d::animation::Solved& solved, std::size_t joint, const glm::mat4& own) {
    const v3d::animation::Pose::Joint& stands = solved.local(joint);
    SolveNode::Place made{ .local = own, .world = solved.world(joint),
        .stands = { .position = stands.translation, .rotation = stands.rotation, .scale = stands.scale } };
    const glm::dmat4 back = glm::inverse(glm::dmat4(solved.above(joint)));
    if (deform::finite(back)) {
        made.local = glm::mat4(back * glm::dmat4(made.world));
    }
    return made;
}

};  // namespace

/**
 **/
SolveNode::SolveNode(unsigned int id, const Group& group) : Node(declare(id, group)), group_(group) {
}

/**
 **/
graph::Declaration SolveNode::declare(unsigned int id, const Group& group) {
    graph::Declaration declaration{ .output = { .item = id, .value = OUTPUT } };
    for (const unsigned int each : group.fixed) {
        declaration.inputs.push_back({ .from = { .item = each, .value = PlacedNode::OUTPUT } });
    }
    for (const Member& each : group.members) {
        declaration.inputs.push_back({ .from = { .item = each.item, .value = PoseNode::OUTPUT } });
    }
    return declaration;
}

/**
 **/
graph::Value SolveNode::compute(const graph::Reads& reads) const {
    const std::size_t fixed = group_.fixed.size();
    const std::size_t count = fixed + group_.members.size();
    v3d::animation::Skeleton skeleton;
    v3d::animation::Pose pose;
    skeleton.joints.resize(count);
    pose.joints.resize(count);

    std::vector<Standing::Stand> sheared;
    std::vector<evaluation::Placed> own;    // where each joint is before any constraint
    own.reserve(count);
    for (std::size_t joint = 0; joint < fixed; joint++) {
        own.push_back(reads.get<evaluation::Placed>(joint));
        sheared.push_back({ .joint = static_cast<std::uint16_t>(joint), .local = own.back().world });
    }
    for (std::size_t joint = fixed; joint < count; joint++) {
        const Member& member = group_.members[joint - fixed];
        const Pose& held = reads.get<Pose>(joint);
        own.push_back(evaluation::under(held, member.above ? &own[*member.above] : nullptr));
        if (member.above) {
            skeleton.joints[joint].parent = static_cast<std::int32_t>(*member.above);
        }
        const v3d::type::Transform stands = held.stands();
        pose.joints[joint] = { .translation = stands.position, .rotation = stands.rotation, .scale = stands.scale };
        if (held.flat) {
            sheared.push_back({ .joint = static_cast<std::uint16_t>(joint), .local = own.back().local });
        }
    }
    if (!sheared.empty()) {
        skeleton.constraints.push_back(boost::make_shared<Standing>(sheared));
    }

    std::vector<std::uint16_t> posed;
    for (const Bound& each : group_.constraints) {
        const Pose& holder = reads.get<Pose>(fixed + each.holder);
        constraint::Kind::Numbers numbers;
        for (const auto& [setting, path] : each.paths) {
            numbers[setting] = holder.constraints.at(path).value;
        }
        if (numbers.at("weight") > 0.0F) {
            skeleton.constraints.push_back(each.kind->solver(each.joined, numbers));
            posed.insert(posed.end(), each.joined.joints.begin(), each.joined.joints.end());
        }
    }

    Places places;
    if (!posed.empty()) {
        v3d::animation::Solved solved;
        v3d::animation::solve(skeleton, pose, &solved);
        for (const std::uint16_t joint : posed) {
            places.emplace(group_.members[joint - fixed].item, placeOf(solved, joint, own[joint].local));
        }
    }
    return graph::Value::of(places, places.size() * sizeof(Places::value_type));
}

};  // namespace v3d::editor::scene::node
