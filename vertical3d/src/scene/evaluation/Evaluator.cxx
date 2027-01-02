/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Evaluator.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <api/type/Transform.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/graph/Graph.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/node/PlacedNode.h>
#include <vertical3d/src/scene/node/PoseNode.h>
#include <vertical3d/src/scene/node/ShapeNode.h>
#include <vertical3d/src/scene/node/SolveNode.h>
#include <vertical3d/src/scene/node/StackNode.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Timeline.h>

#include "Evaluation.h"
#include "Groups.h"
#include "Placed.h"
#include "Shape.h"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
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
 * Whether two lattices' control points hold the same numbers, or neither item is one.
 **/
bool same(const std::optional<item::lattice::Cage>& first, const std::optional<item::lattice::Cage>& second) {
    if (!first || !second) {
        return first.has_value() == second.has_value();
    }
    if (first->counts() != second->counts() || first->interpolation() != second->interpolation()) {
        return false;
    }
    for (std::size_t point = 0; point < first->size(); ++point) {
        const glm::vec3& one = first->offset(point);
        const glm::vec3& other = second->offset(point);
        if (!same(one.x, other.x) || !same(one.y, other.y) || !same(one.z, other.z)) {
            return false;
        }
    }
    return true;
}

/**
 * Whether two items hold the same numbers of the same constraints.
 **/
bool same(const item::Item::Numbers& first, const item::Item::Numbers& second) {
    return std::ranges::equal(first, second, [](const auto& one, const auto& other) {
        return one.first == other.first && same(one.second.value, other.second.value) && one.second == other.second;
    });
}

/**
 * Whether two poses of one kind of item hold the same values.
 **/
bool same(item::Item::Kind kind, const Pose& first, const Pose& second) {
    return first.order == second.order && first.lens == second.lens && first.emission == second.emission &&
        same(first.placement, second.placement) && same(first.rest, second.rest) && same(first.flat, second.flat) &&
        same(first.cage, second.cage) && same(first.constraints, second.constraints) &&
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
 * Where a joint's bone ends in the joint's own space, or the origin for any other item.
 **/
glm::vec3 tipOf(const item::Item& item) {
    return item.kind() == item::Item::Kind::Joint ? static_cast<const item::Joint&>(item).tip() : glm::vec3(0.0F);
}

/**
 * A pose or a stack with every number a curve drives put to 0. An edit that leaves it the same
 * changes nothing the curves let show.
 *
 * A rotation some of whose angles have no curve stays as it is, since each angle is read from the
 * whole of it.
 **/
Pose undriven(item::Item::Kind kind, const Pose& pose, const Evaluator::Curves& curves) {
    const bool turned = curves.contains("rotation.x") && curves.contains("rotation.y") && curves.contains("rotation.z");
    std::map<std::string, float> zeros;
    for (const auto& [path, curve] : curves) {
        if (turned || !path.starts_with("rotation.")) {
            zeros.emplace(path, 0.0F);
        }
    }
    return posed(kind, pose, zeros);
}

deform::Stack undriven(deform::Stack stack, const Evaluator::Curves& curves) {
    for (const auto& [path, curve] : curves) {
        stack.set(path, 0.0F);
    }
    return stack;
}

/**
 * The paths edits are pending on that a curve drives. An edit of any other shows without being
 * laid over anything.
 **/
std::set<std::string> covered(const std::set<std::string>& pending, const Evaluator::Curves& curves) {
    std::set<std::string> found;
    std::ranges::copy_if(pending, std::inserter(found, found.end()), [&curves](const std::string& path) { return curves.contains(path); });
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
Evaluator::Evaluator(std::size_t threads) : graph_(threads) {
}

/**
 **/
void Evaluator::add(const item::Item& item) {
    const unsigned int id = item.id();
    const auto [at, fresh] = held_.try_emplace(id, Held{ .kind = item.kind(), .document = item.documentId(), .tip = tipOf(item), .authored = placing(item) });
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
    std::ignore = regroup();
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
    std::ignore = regroup();
}

/**
 **/
void Evaluator::clear() noexcept {
    graph_.clear();
    held_.clear();
    documents_.clear();
    referrers_.clear();
    constraints_ = constraint::List();
    groups_.clear();
    resting_.reset();
}

/**
 **/
std::expected<void, v3d::type::Failure> Evaluator::parent(unsigned int child, unsigned int parent) {
    Held& held = held_.at(child);
    if (parent != 0) {
        std::ignore = held_.at(parent);
    }
    // the groups are found by following the parents up, so they make no circle
    for (auto at = held_.find(parent); at != held_.end(); at = held_.find(at->second.parent)) {
        if (at->first == child) {
            return v3d::type::fail("an item cannot be placed by itself");
        }
    }
    const unsigned int before = held.parent;
    held.parent = parent;
    std::expected<void, v3d::type::Failure> put = regroup(child);
    if (!put) {
        held.parent = before;
    }
    return put;
}

/**
 **/
void Evaluator::constrain(const constraint::List& list) {
    constraints_ = list;
    std::ignore = regroup();
}

/**
 **/
Groups Evaluator::grouped() const {
    if (constraints_.empty()) {
        return {};
    }
    return groupsOf(constraints_, {
        .item = [this](std::int64_t document) {
            const auto found = documents_.find(document);
            return found == documents_.end() ? 0U : found->second;
        },
        .parent = [this](unsigned int id) {
            const unsigned int parent = held_.at(id).parent;
            return held_.contains(parent) ? parent : 0U;
        },
        .tip = [this](unsigned int id) { return held_.at(id).tip; } });
}

/**
 **/
std::expected<void, v3d::type::Failure> Evaluator::regroup(unsigned int linked) {
    Groups groups = grouped();
    // the group that poses each item which one poses now or did
    std::map<unsigned int, unsigned int> solves = posedBy(groups);
    for (const auto& [id, group] : posedBy(groups_)) {
        solves.try_emplace(id, 0U);
    }
    if (linked != 0) {
        solves.try_emplace(linked, 0U);
    }
    graph::Graph::Nodes nodes;
    for (const auto& [name, group] : groups) {
        const auto found = groups_.find(name);
        if (found == groups_.end() || found->second != group) {
            nodes.push_back(boost::make_shared<node::SolveNode>(name, group));
        }
    }
    std::erase_if(solves, [this, linked](const auto& each) {
        const auto found = held_.find(each.first);
        return found == held_.end() || (found->second.solve == each.second && each.first != linked);
    });
    for (const auto& [id, solve] : solves) {
        nodes.push_back(boost::make_shared<node::PlacedNode>(node::PlacedNode::Link{ .item = id, .parent = held_.at(id).parent, .solve = solve }));
    }
    if (!nodes.empty()) {
        if (std::expected<void, v3d::type::Failure> put = graph_.put(nodes); !put) {
            return put;
        }
    }
    for (const auto& [id, solve] : solves) {
        held_.at(id).solve = solve;
    }
    for (const auto& [name, group] : groups_) {
        if (!groups.contains(name)) {
            graph_.remove({ .item = name, .value = node::SolveNode::OUTPUT });
        }
    }
    groups_ = std::move(groups);
    return {};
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

    if (held.curves == posing) {
        return;
    }
    const bool keyed = !posing.empty();
    const bool turned = keyed == held.curves.empty();
    held.curves = posing;
    // the graph may hold a value of a number that had a curve and has none now
    graph_.set({ .item = id, .value = node::PoseNode::AUTHORED }, graph::Value::of(held.authored));
    if (keyed) {
        graph_.set({ .item = id, .value = node::PoseNode::CURVES }, graph::Value::of(posing));
    }
    if (turned && keyed) {
        graph_.set({ .item = id, .value = node::PoseNode::PENDING }, graph::Value::of(node::PoseNode::Pending()));
    }
    if (turned) {
        // a pose reads only what is authored, so it cannot make a cycle
        std::ignore = graph_.put({ boost::make_shared<node::PoseNode>(id, held.kind, keyed) });
    }
    if (!keyed) {
        graph_.remove({ .item = id, .value = node::PoseNode::CURVES });
        graph_.remove({ .item = id, .value = node::PoseNode::PENDING });
    }
    coverPose(id, held);
}

/**
 **/
void Evaluator::update(const item::Item& item, const std::set<std::string>& pending) {
    const unsigned int id = item.id();
    Held& held = held_.at(id);
    std::set<std::string> placed;
    std::set<std::string> bent;
    for (const std::string& path : pending) {
        (deform::Stack::owns(path) ? bent : placed).insert(path);
    }

    const Pose now = placing(item);
    const bool moved = !same(held.kind, held.authored, now);
    if (moved) {
        const bool shows = !same(held.kind, undriven(held.kind, held.authored, held.curves), undriven(held.kind, now, held.curves));
        held.authored = now;
        if (shows) {
            graph_.set({ .item = id, .value = node::PoseNode::AUTHORED }, graph::Value::of(now));
        }
    }
    if (moved || held.pending != placed) {
        held.pending = placed;
        coverPose(id, held);
    }

    if (const glm::vec3 tip = tipOf(item); tip != held.tip) {
        held.tip = tip;
        std::ignore = regroup();
    }

    const bool edited = held.stackPending != bent;
    held.stackPending = bent;
    if (item.kind() == item::Item::Kind::Mesh) {
        updateMesh(static_cast<const item::Mesh&>(item), &held);
    }
    if (edited) {
        coverStack(id, held);
    }
}

/**
 **/
void Evaluator::coverPose(unsigned int id, const Held& held) {
    const graph::Name authored{ .item = id, .value = node::PoseNode::AUTHORED };
    const graph::Name pending{ .item = id, .value = node::PoseNode::PENDING };
    const std::set<std::string> over = covered(held.pending, held.curves);
    if (over.empty()) {
        graph_.uncover(authored);
        graph_.uncover(pending);
        return;
    }
    graph_.overlay(authored, graph::Value::of(held.authored));
    graph_.overlay(pending, graph::Value::of(over));
}

/**
 **/
void Evaluator::coverStack(unsigned int id, const Held& held) {
    const graph::Name authored{ .item = id, .value = node::StackNode::AUTHORED };
    const graph::Name pending{ .item = id, .value = node::StackNode::PENDING };
    const std::set<std::string> over = covered(held.stackPending, held.stackCurves);
    if (over.empty() || held.stack.empty()) {
        graph_.uncover(authored);
        graph_.uncover(pending);
        return;
    }
    graph_.overlay(authored, graph::Value::of(held.stack));
    graph_.overlay(pending, graph::Value::of(over));
}

/**
 **/
void Evaluator::updateMesh(const item::Mesh& mesh, Held* held) {
    const bool fresh = !held->geometry;
    if (held->geometry != mesh.geometry() || held->changes != mesh.geometry()->changes()) {
        held->geometry = mesh.geometry();
        held->changes = mesh.geometry()->changes();
        graph_.set({ .item = mesh.id(), .value = node::ShapeNode::AUTHORED }, graph::Value::live(held->geometry, [geometry = held->geometry]() {
            return graph::Value::of(node::ShapeNode::Geometry(boost::make_shared<v3d::brep::BRep>(*geometry)));
        }));
    }
    if (!fresh && held->stack == mesh.deformers()) {
        return;
    }
    const bool shows = fresh || undriven(held->stack, held->stackCurves) != undriven(mesh.deformers(), held->stackCurves);
    held->stack = mesh.deformers();
    if (held->stack.empty()) {
        held->shape = Shape();
        held->revisions.clear();
    }
    if (shows) {
        putDeformers(mesh.id(), held);
    } else {
        coverStack(mesh.id(), *held);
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
            const bool shapeless = reference.result == deform::Reference::Result::Shape && from != 0 && !held_.at(from).geometry;
            const bool cageless = reference.result == deform::Reference::Result::Cage && from != 0 &&
                held_.at(from).kind != item::Item::Kind::Lattice;
            if (shapeless || cageless) {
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
        graph_.set({ .item = id, .value = node::StackNode::PENDING }, graph::Value::of(node::PoseNode::Pending()));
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
    coverStack(id, *held);
}

/**
 **/
Shape Evaluator::shaped(unsigned int id, Held* held, const node::ShapeNode::Geometry& geometry) {
    if (geometry == held->geometry) {
        return { .geometry = geometry, .source = { .geometry = geometry }, .revision = held->changes };
    }
    const Shape& last = held->shape;
    const Shape::Source source{ .geometry = held->geometry, .item = id };
    if (const auto handed = held->revisions.find(geometry); handed != held->revisions.end()) {
        if (last.revision != handed->second) {
            held->shape = { .geometry = geometry, .source = source, .revision = handed->second };
        }
        return held->shape;
    }
    const bool current = last.source.geometry == held->geometry && held->shapeChanges == held->changes;
    if (!current || !same(*last.geometry, *geometry)) {
        held->shape = { .geometry = geometry, .source = source, .revision = ++shapes_ };
        held->shapeChanges = held->changes;
    }
    std::erase_if(held->revisions, [](const auto& each) { return each.first.expired(); });
    held->revisions.emplace(geometry, held->shape.revision);
    return held->shape;
}

/**
 **/
void Evaluator::sort() {
    for (auto& [id, held] : held_) {
        if (held.cut) {
            putDeformers(id, &held);
        }
    }
    moving_.clear();
    for (auto& [id, held] : held_) {
        held.moving = false;
        for (const char* value : { node::PoseNode::OUTPUT, node::PlacedNode::OUTPUT, node::StackNode::OUTPUT, node::ShapeNode::OUTPUT }) {
            held.moving = held.moving || graph_.timed({ .item = id, .value = value });
        }
        if (held.moving) {
            name(id, held, &moving_);
        }
    }
}

/**
 **/
void Evaluator::name(unsigned int id, const Held& held, std::vector<graph::Name>* names) {
    names->push_back({ .item = id, .value = node::PoseNode::OUTPUT });
    names->push_back({ .item = id, .value = node::PlacedNode::OUTPUT });
    // a mesh with no deformers shows the geometry it holds, which needs no computing
    if (!held.stack.empty()) {
        names->push_back({ .item = id, .value = node::StackNode::OUTPUT });
        names->push_back({ .item = id, .value = node::ShapeNode::OUTPUT });
    }
}

/**
 **/
Evaluation Evaluator::evaluate(float frame, Edits edits) {
    // the items that do not depend on the frame are read again only after a change. A pending edit
    // is laid over a keyed item alone, so it reaches none of them
    const bool changed = !resting_ || rested_ != graph_.changes();
    if (changed) {
        sort();
    }
    std::vector<graph::Name> every;
    if (changed) {
        for (const auto& [id, held] : held_) {
            name(id, held, &every);
        }
    }
    const std::vector<graph::Value> values =
        graph_.evaluate(changed ? every : moving_, frame, edits == Edits::Shown ? graph::Graph::Overlays::Read : graph::Graph::Overlays::Ignored);

    const boost::shared_ptr<Evaluation> resting = changed ? boost::make_shared<Evaluation>() : boost::shared_ptr<Evaluation>();
    Evaluation moving(changed ? boost::shared_ptr<const Evaluation>(resting) : resting_);
    std::size_t at = 0;
    for (auto& [id, held] : held_) {
        if (!held.moving && !changed) {
            continue;
        }
        Evaluation& evaluation = held.moving ? moving : *resting;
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
    if (changed) {
        resting_ = resting;
        rested_ = graph_.changes();
    }
    return moving;
}

/**
 **/
void Evaluator::ahead(const Timeline& timeline) {
    if (!resting_ || rested_ != graph_.changes() || moving_.empty()) {
        return;
    }
    const int span = timeline.end - timeline.start + 1;
    std::vector<float> frames;
    frames.reserve(static_cast<std::size_t>(span));
    for (int after = 1; after < span; ++after) {
        frames.push_back(static_cast<float>(timeline.start + ((timeline.frame - timeline.start + after) % span)));
    }
    graph_.ahead(moving_, frames);
}

/**
 **/
void Evaluator::collect() {
    graph_.collect();
}

/**
 **/
std::size_t Evaluator::begun() const noexcept {
    return graph_.begun();
}

/**
 **/
std::vector<float> Evaluator::frames() const {
    return graph_.frames();
}

/**
 **/
void Evaluator::bound(std::size_t bytes) {
    graph_.bound(bytes);
}

/**
 **/
std::size_t Evaluator::bytes() const noexcept {
    return graph_.bytes();
}

/**
 **/
const std::vector<graph::Name>& Evaluator::computed() const noexcept {
    return graph_.computed();
}

};  // namespace v3d::editor::scene::evaluation
