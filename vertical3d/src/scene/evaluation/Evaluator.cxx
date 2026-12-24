/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Evaluator.h"

#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/node/PlacedNode.h>
#include <vertical3d/src/scene/node/PoseNode.h>
#include <vertical3d/src/scene/Properties.h>

#include "Evaluation.h"
#include "Placed.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::editor::scene::evaluation {

namespace {

/**
 * Whether two numbers are the same one. A zero and a negative zero are not, since they can give
 * different results.
 **/
bool same(float first, float second) {
    return std::bit_cast<std::uint32_t>(first) == std::bit_cast<std::uint32_t>(second);
}

/**
 * Whether two placements hold the same numbers.
 **/
bool same(const v3d::type::Transform& first, const v3d::type::Transform& second) {
    for (int axis = 0; axis < 3; ++axis) {
        if (!same(first.position[axis], second.position[axis]) || !same(first.scale[axis], second.scale[axis])) {
            return false;
        }
    }
    return same(first.rotation.x, second.rotation.x) && same(first.rotation.y, second.rotation.y) &&
        same(first.rotation.z, second.rotation.z) && same(first.rotation.w, second.rotation.w);
}

/**
 * Whether two poses of one kind of item hold the same values.
 **/
bool same(item::Item::Kind kind, const Pose& first, const Pose& second) {
    return first.order == second.order && first.lens == second.lens && first.emission == second.emission &&
        same(first.placement, second.placement) &&
        std::ranges::all_of(added(kind), [&](const Pose::Property& property) { return same(property.read(first), property.read(second)); });
}

};  // namespace

/**
 **/
void Evaluator::add(const item::Item& item) {
    const unsigned int id = item.id();
    const auto [at, fresh] = held_.try_emplace(id, Held{ .kind = item.kind(), .authored = pose(item) });
    if (!fresh) {
        return;
    }
    graph_.set({ .item = id, .value = node::PoseNode::AUTHORED }, graph::Value::of(at->second.authored));
    // neither node reads another item, so they cannot make a cycle
    std::ignore = graph_.put({ boost::make_shared<node::PoseNode>(id, item.kind(), false), boost::make_shared<node::PlacedNode>(node::PlacedNode::Link{ .item = id }) });
}

/**
 **/
void Evaluator::remove(unsigned int id) {
    std::ignore = held_.at(id);
    for (const char* value : { node::PlacedNode::OUTPUT, node::PoseNode::OUTPUT, node::PoseNode::PENDING, node::PoseNode::CURVES, node::PoseNode::AUTHORED }) {
        graph_.remove({ .item = id, .value = value });
    }
    held_.erase(id);
}

/**
 **/
void Evaluator::clear() noexcept {
    graph_.clear();
    held_.clear();
}

/**
 **/
std::expected<void, v3d::type::Failure> Evaluator::parent(unsigned int child, unsigned int parent) {
    std::ignore = held_.at(child);
    if (parent != 0) {
        std::ignore = held_.at(parent);
    }
    return graph_.put({ boost::make_shared<node::PlacedNode>(node::PlacedNode::Link{ .item = child, .parent = parent }) });
}

/**
 **/
void Evaluator::curves(unsigned int id, const Curves& curves) {
    Held& held = held_.at(id);
    const bool keyed = !curves.empty();
    if (keyed) {
        graph_.set({ .item = id, .value = node::PoseNode::CURVES }, graph::Value::of(curves));
    }
    if (keyed == held.keyed) {
        return;
    }
    held.keyed = keyed;
    if (keyed) {
        graph_.set({ .item = id, .value = node::PoseNode::PENDING }, graph::Value::of(held.pending));
    }
    // a pose reads only what is authored, so it cannot make a cycle
    std::ignore = graph_.put({ boost::make_shared<node::PoseNode>(id, held.kind, keyed) });
    if (!keyed) {
        graph_.remove({ .item = id, .value = node::PoseNode::CURVES });
        graph_.remove({ .item = id, .value = node::PoseNode::PENDING });
    }
}

/**
 **/
void Evaluator::update(const item::Item& item, const std::set<std::string>& pending) {
    Held& held = held_.at(item.id());
    const Pose now = pose(item);
    if (!same(held.kind, held.authored, now)) {
        held.authored = now;
        graph_.set({ .item = item.id(), .value = node::PoseNode::AUTHORED }, graph::Value::of(now));
    }
    if (held.pending != pending) {
        held.pending = pending;
        if (held.keyed) {
            graph_.set({ .item = item.id(), .value = node::PoseNode::PENDING }, graph::Value::of(pending));
        }
    }
}

/**
 **/
Evaluation Evaluator::evaluate(float frame) {
    std::vector<graph::Name> wanted;
    wanted.reserve(held_.size() * 2);
    for (const auto& [id, held] : held_) {
        wanted.push_back({ .item = id, .value = node::PoseNode::OUTPUT });
        wanted.push_back({ .item = id, .value = node::PlacedNode::OUTPUT });
    }
    const std::vector<graph::Value> values = graph_.evaluate(wanted, frame);

    Evaluation evaluation;
    for (std::size_t i = 0; i < wanted.size(); i += 2) {
        evaluation.pose(wanted[i].item, values[i].as<Pose>());
        evaluation.place(wanted[i].item, values[i + 1].as<Placed>());
    }
    return evaluation;
}

/**
 **/
const std::vector<graph::Name>& Evaluator::computed() const noexcept {
    return graph_.computed();
}

};  // namespace v3d::editor::scene::evaluation
