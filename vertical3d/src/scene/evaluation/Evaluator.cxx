/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Evaluator.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/node/PlacedNode.h>
#include <vertical3d/src/scene/node/PoseNode.h>
#include <vertical3d/src/scene/node/ShapeNode.h>
#include <vertical3d/src/scene/node/StackNode.h>
#include <vertical3d/src/scene/Properties.h>

#include "Evaluation.h"
#include "Placed.h"
#include "Shape.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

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
 * Whether two rests hold the same numbers, or neither item has one.
 **/
bool same(const std::optional<v3d::type::Transform>& first, const std::optional<v3d::type::Transform>& second) {
    return first && second ? same(*first, *second) : first.has_value() == second.has_value();
}

/**
 * Whether two 2D joints rest at the same numbers and inherit the same, or neither item is one.
 * added() gives their own numbers.
 **/
bool same(const std::optional<item::flat::Pose>& first, const std::optional<item::flat::Pose>& second) {
    if (!first || !second) {
        return first.has_value() == second.has_value();
    }
    const item::flat::Placement& one = first->rest;
    const item::flat::Placement& other = second->rest;
    const auto both = [](const glm::vec2& left, const glm::vec2& right) { return same(left.x, right.x) && same(left.y, right.y); };
    return first->inherit == second->inherit && both(one.translation, other.translation) && same(one.rotation, other.rotation) &&
        both(one.scale, other.scale) && both(one.shear, other.shear);
}

/**
 * Whether two poses of one kind of item hold the same values.
 **/
bool same(item::Item::Kind kind, const Pose& first, const Pose& second) {
    return first.order == second.order && first.lens == second.lens && first.emission == second.emission &&
        same(first.placement, second.placement) && same(first.rest, second.rest) && same(first.flat, second.flat) &&
        std::ranges::all_of(added(kind), [&](const Pose::Property& property) { return same(property.read(first), property.read(second)); });
}

/**
 * What an item holds of its pose, without its deformers' numbers. Those are held apart, so that a
 * change to one places nothing again.
 **/
Pose placing(const item::Item& item) {
    Pose found = pose(item);
    found.deformers.clear();
    return found;
}

/**
 * Whether two meshes made from one have the same points.
 **/
bool same(const v3d::brep::BRep& first, const v3d::brep::BRep& second) {
    for (v3d::brep::Index vertex = 0; vertex < first.vertexCount(); ++vertex) {
        const glm::vec3 one = first.vertex(vertex)->point();
        const glm::vec3 other = second.vertex(vertex)->point();
        if (!same(one.x, other.x) || !same(one.y, other.y) || !same(one.z, other.z)) {
            return false;
        }
    }
    return true;
}

};  // namespace

/**
 **/
void Evaluator::add(const item::Item& item) {
    const unsigned int id = item.id();
    const auto [at, fresh] = held_.try_emplace(id, Held{ .kind = item.kind(), .document = item.documentId(), .authored = placing(item) });
    if (!fresh) {
        return;
    }
    graph_.set({ .item = id, .value = node::PoseNode::AUTHORED }, graph::Value::of(at->second.authored));
    // neither node reads another item, so they cannot make a cycle
    std::ignore = graph_.put({ boost::make_shared<node::PoseNode>(id, item.kind(), false), boost::make_shared<node::PlacedNode>(node::PlacedNode::Link{ .item = id }) });
    if (item.kind() == item::Item::Kind::Mesh) {
        updateMesh(static_cast<const item::Mesh&>(item), &at->second);
    }
    if (item.documentId() != 0) {
        documents_[item.documentId()] = id;
        putReferrers(item.documentId());
    }
}

/**
 **/
void Evaluator::remove(unsigned int id) {
    Held& held = held_.at(id);
    const std::int64_t document = held.document;
    refer(id, &held, {});
    for (const char* value : { node::PlacedNode::OUTPUT, node::PoseNode::OUTPUT, node::PoseNode::PENDING, node::PoseNode::CURVES, node::PoseNode::AUTHORED,
        node::ShapeNode::OUTPUT, node::ShapeNode::AUTHORED, node::StackNode::OUTPUT, node::StackNode::PENDING, node::StackNode::CURVES,
        node::StackNode::AUTHORED }) {
        graph_.remove({ .item = id, .value = value });
    }
    held_.erase(id);
    if (document != 0) {
        documents_.erase(document);
        putReferrers(document);
    }
}

/**
 **/
void Evaluator::clear() noexcept {
    graph_.clear();
    held_.clear();
    documents_.clear();
    referrers_.clear();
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
    Curves posing;
    Curves bending;
    for (const auto& [path, curve] : curves) {
        (deform::Stack::owns(path) ? bending : posing).emplace(path, curve);
    }
    if (held.stackCurves != bending) {
        held.stackCurves = bending;
        putDeformers(id, &held);
    }

    const bool keyed = !posing.empty();
    if (keyed) {
        graph_.set({ .item = id, .value = node::PoseNode::CURVES }, graph::Value::of(posing));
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
    const Pose now = placing(item);
    if (!same(held.kind, held.authored, now)) {
        held.authored = now;
        graph_.set({ .item = item.id(), .value = node::PoseNode::AUTHORED }, graph::Value::of(now));
    }
    std::set<std::string> placed;
    std::set<std::string> bent;
    for (const std::string& path : pending) {
        (deform::Stack::owns(path) ? bent : placed).insert(path);
    }
    if (held.pending != placed) {
        held.pending = placed;
        if (held.keyed) {
            graph_.set({ .item = item.id(), .value = node::PoseNode::PENDING }, graph::Value::of(placed));
        }
    }
    if (held.stackPending != bent) {
        held.stackPending = bent;
        putDeformers(item.id(), &held);
    }
    if (item.kind() == item::Item::Kind::Mesh) {
        updateMesh(static_cast<const item::Mesh&>(item), &held);
    }
}

/**
 **/
void Evaluator::updateMesh(const item::Mesh& mesh, Held* held) {
    const bool fresh = !held->geometry;
    if (held->geometry != mesh.geometry() || held->changes != mesh.geometry()->changes()) {
        held->geometry = mesh.geometry();
        held->changes = mesh.geometry()->changes();
        graph_.set({ .item = mesh.id(), .value = node::ShapeNode::AUTHORED }, graph::Value::of(held->geometry));
    }
    if (fresh || held->stack != mesh.deformers()) {
        held->stack = mesh.deformers();
        if (held->stack.empty()) {
            held->shape = Shape();
        }
        putDeformers(mesh.id(), held);
    }
}

/**
 **/
node::ShapeNode::Sources Evaluator::sourcesOf(unsigned int id, const deform::Stack& stack) const {
    node::ShapeNode::Sources sources;
    for (const deform::Deformer& deformer : stack.deformers()) {
        for (const deform::Reference& reference : deformer.kind->references(deformer)) {
            unsigned int from = id;
            if (reference.item != 0) {
                const auto found = documents_.find(reference.item);
                from = found == documents_.end() ? 0 : found->second;
            }
            if (from != 0 && reference.result == deform::Reference::Result::Shape && !held_.at(from).geometry) {
                from = 0;
            }
            sources.push_back({ .item = from, .result = reference.result });
        }
    }
    return sources;
}

/**
 **/
void Evaluator::refer(unsigned int id, Held* held, const std::set<std::int64_t>& to) {
    for (const std::int64_t document : held->refers) {
        const auto found = referrers_.find(document);
        found->second.erase(id);
        if (found->second.empty()) {
            referrers_.erase(found);
        }
    }
    held->refers = to;
    for (const std::int64_t document : to) {
        referrers_[document].insert(id);
    }
}

/**
 **/
void Evaluator::putReferrers(std::int64_t document) {
    const auto found = referrers_.find(document);
    if (found == referrers_.end()) {
        return;
    }
    const std::set<unsigned int> items = found->second;
    for (const unsigned int id : items) {
        putDeformers(id, &held_.at(id));
    }
}

/**
 **/
std::vector<unsigned int> Evaluator::cycle(unsigned int id, const deform::Stack& deformers) const {
    std::vector<unsigned int> items;
    // the graph holds no cycle, so any there is goes through the node given, and starts with it
    for (const graph::Name& name : graph_.cycle({ boost::make_shared<node::ShapeNode>(id, !deformers.empty(), sourcesOf(id, deformers)) })) {
        items.push_back(name.item);
    }
    return items;
}

/**
 **/
void Evaluator::putDeformers(unsigned int id, Held* held) {
    if (!held->geometry) {
        return;
    }
    std::set<std::int64_t> others;
    for (const deform::Deformer& deformer : held->stack.deformers()) {
        for (const deform::Reference& reference : deformer.kind->references(deformer)) {
            if (reference.item != 0) {
                others.insert(reference.item);
            }
        }
    }
    refer(id, held, others);
    const bool deformed = !held->stack.empty();
    const bool keyed = deformed && !held->stackCurves.empty();
    if (deformed) {
        graph_.set({ .item = id, .value = node::StackNode::AUTHORED }, graph::Value::of(held->stack));
    }
    if (keyed) {
        graph_.set({ .item = id, .value = node::StackNode::CURVES }, graph::Value::of(held->stackCurves));
        graph_.set({ .item = id, .value = node::StackNode::PENDING }, graph::Value::of(held->stackPending));
    }
    graph::Graph::Nodes nodes{ boost::make_shared<node::ShapeNode>(id, deformed, sourcesOf(id, held->stack)) };
    if (deformed) {
        nodes.push_back(boost::make_shared<node::StackNode>(id, keyed));
    }
    held->cut = !graph_.put(nodes);
    if (held->cut) {
        // with nothing read from another item, there is no cycle to make
        nodes.front() = boost::make_shared<node::ShapeNode>(id, deformed, node::ShapeNode::Sources());
        std::ignore = graph_.put(nodes);
    }
    if (!deformed) {
        graph_.remove({ .item = id, .value = node::StackNode::OUTPUT });
        graph_.remove({ .item = id, .value = node::StackNode::AUTHORED });
    }
    if (!keyed) {
        graph_.remove({ .item = id, .value = node::StackNode::CURVES });
        graph_.remove({ .item = id, .value = node::StackNode::PENDING });
    }
}

/**
 **/
Shape Evaluator::shaped(unsigned int id, Held* held, const node::ShapeNode::Geometry& geometry) {
    if (geometry == held->geometry) {
        return { .geometry = geometry, .source = { .geometry = geometry }, .revision = held->changes };
    }
    const Shape& last = held->shape;
    const bool current = last.source.geometry == held->geometry && held->shapeChanges == held->changes;
    if (!current || (last.geometry != geometry && !same(*last.geometry, *geometry))) {
        held->shape = { .geometry = geometry, .source = { .geometry = held->geometry, .item = id }, .revision = ++shapes_ };
        held->shapeChanges = held->changes;
    }
    return held->shape;
}

/**
 **/
Evaluation Evaluator::evaluate(float frame) {
    for (auto& [id, held] : held_) {
        if (held.cut) {
            putDeformers(id, &held);
        }
    }
    std::vector<graph::Name> wanted;
    wanted.reserve(held_.size() * 2);
    for (const auto& [id, held] : held_) {
        wanted.push_back({ .item = id, .value = node::PoseNode::OUTPUT });
        wanted.push_back({ .item = id, .value = node::PlacedNode::OUTPUT });
        // a mesh with no deformers shows the geometry it holds, which needs no computing
        if (!held.stack.empty()) {
            wanted.push_back({ .item = id, .value = node::StackNode::OUTPUT });
            wanted.push_back({ .item = id, .value = node::ShapeNode::OUTPUT });
        }
    }
    const std::vector<graph::Value> values = graph_.evaluate(wanted, frame);

    Evaluation evaluation;
    std::size_t at = 0;
    for (auto& [id, held] : held_) {
        Pose pose = values[at++].as<Pose>();
        evaluation.place(id, values[at++].as<Placed>());
        if (!held.stack.empty()) {
            for (const auto& [path, number] : values[at++].as<deform::Stack>().numbers()) {
                pose.deformers.push_back({ .path = path, .value = number });
            }
            evaluation.shape(id, shaped(id, &held, values[at++].as<node::ShapeNode::Geometry>()));
        } else if (held.geometry) {
            evaluation.shape(id, shaped(id, &held, held.geometry));
        }
        evaluation.pose(id, pose);
    }
    return evaluation;
}

/**
 **/
const std::vector<graph::Name>& Evaluator::computed() const noexcept {
    return graph_.computed();
}

};  // namespace v3d::editor::scene::evaluation
