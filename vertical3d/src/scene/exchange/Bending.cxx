/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Bending.h"

#include <api/animation/Curve.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/graph/Name.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/node/PlacedNode.h>
#include <vertical3d/src/scene/node/ShapeNode.h>
#include <vertical3d/src/scene/node/StackNode.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Keys.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::scene::exchange {

namespace {

using Documents = std::unordered_map<std::int64_t, boost::shared_ptr<item::Item>>;

/**
 * What a reference of a deformer on a mesh item reads, or null for an item there is not.
 **/
boost::shared_ptr<item::Item> readBy(const deform::Reference& reference, const boost::shared_ptr<item::Item>& mesh, const Documents& documents) {
    if (reference.item == 0) {
        return mesh;
    }
    const auto found = documents.find(reference.item);
    return found == documents.end() ? nullptr : found->second;
}

/**
 * Take the curves of an item: those of its deformers' numbers, or every other.
 **/
void takeCurves(const Scene& scene, unsigned int id, bool deformers, Bending::Keyed* keyed) {
    for (const auto& [path, curve] : scene.curves(id)) {
        if (deform::Stack::owns(path) == deformers) {
            keyed->take(curve);
        }
    }
}

/**
 * Take the curves of a lattice's control points.
 **/
void takePoints(const Scene& scene, unsigned int id, Bending::Keyed* keyed) {
    for (const auto& [path, curve] : scene.curves(id)) {
        if (item::lattice::Cage::partAt(path)) {
            keyed->take(curve);
        }
    }
}

/**
 * Take the curves that change what a deformer reads of other items.
 *
 * @param met the items whose shapes were followed, so that no shape is followed twice
 **/
void takeRead(const Scene& scene, const Documents& documents, const boost::shared_ptr<item::Item>& mesh, const deform::Deformer& deformer,
    std::set<unsigned int>* met, Bending::Keyed* keyed) {
    std::map<unsigned int, std::size_t> movers;     // how many of the matrices read each item moves
    std::size_t matrices = 0;
    for (const deform::Reference& reference : deformer.kind->references(deformer)) {
        const boost::shared_ptr<item::Item> read = readBy(reference, mesh, documents);
        if (!read) {
            continue;
        }
        if (reference.result == deform::Reference::Result::World) {
            matrices++;
            movers[read->id()]++;
            for (const boost::shared_ptr<item::Item>& above : scene.ancestors(read->id())) {
                movers[above->id()]++;
            }
        } else if (reference.result == deform::Reference::Result::Cage) {
            takePoints(scene, read->id(), keyed);
        } else if (const boost::shared_ptr<item::Mesh> other = item::as<item::Mesh>(read); other && met->insert(other->id()).second) {
            takeCurves(scene, other->id(), true, keyed);
            for (const deform::Deformer& each : other->deformers().deformers()) {
                if (each.on) {
                    takeRead(scene, documents, read, each, met, keyed);
                }
            }
        }
    }
    // what moves a mesh and all its joints, or a mesh and the lattice or the surface it bends by,
    // leaves the points where they are in the mesh
    const bool within = deformer.kind->binds() || deformer.kind->refers() == item::Item::Kind::Lattice || deformer.kind->wraps();
    for (const auto& [id, moved] : movers) {
        if (!within || moved < matrices) {
            takeCurves(scene, id, false, keyed);
        }
    }
}

/**
 * What each reference of each deformer on a mesh item is read from. One that is off reads nothing.
 **/
node::ShapeNode::Sources sourcesOf(const deform::Stack& stack, const boost::shared_ptr<item::Item>& mesh, const Documents& documents) {
    node::ShapeNode::Sources sources;
    for (const deform::Deformer& deformer : stack.deformers()) {
        for (const deform::Reference& reference : deformer.kind->references(deformer)) {
            const boost::shared_ptr<item::Item> read = deformer.on ? readBy(reference, mesh, documents) : nullptr;
            const bool there = read && (reference.result == deform::Reference::Result::World ||
                (reference.result == deform::Reference::Result::Shape && read->kind() == item::Item::Kind::Mesh && read->id() != mesh->id()) ||
                (reference.result == deform::Reference::Result::Cage && read->kind() == item::Item::Kind::Lattice));
            sources.push_back({ .item = there ? read->id() : 0, .result = reference.result });
        }
    }
    return sources;
}

};  // namespace

/**
 **/
void Bending::Keyed::take(const v3d::animation::Curve& curve) {
    if (!curve.empty()) {
        take(Keyed{ .first = curve.keys().front().frame, .last = curve.keys().back().frame, .moving = curve.keys().size() > 1 });
    }
}

/**
 **/
void Bending::Keyed::take(const Keyed& other) {
    first = std::min(first, other.first);
    last = std::max(last, other.last);
    moving = moving || other.moving;
}

/**
 **/
Bending::Bending(const Scene& scene, const item::Mesh& mesh, const Bent& bent) : bent_(bent), mesh_(mesh.id()) {
    const boost::shared_ptr<item::Item> own = scene.item(mesh.id());
    Documents documents;
    for (const boost::shared_ptr<item::Item>& each : scene.items()) {
        documents.emplace(each->documentId(), each);
    }
    Keyed keyed;
    for (const auto& [path, curve] : scene.curves(mesh.id())) {
        if (deform::Stack::owns(path) && !curve.empty()) {
            curves_.emplace(path, curve);
            keyed.take(curve);
        }
    }
    for (const deform::Deformer& deformer : bent_.stack.deformers()) {
        Keyed read;
        if (deformer.on) {
            std::set<unsigned int> met{ mesh_ };
            takeRead(scene, documents, own, deformer, &met, &read);
        }
        led_.push_back(read.moving);
        keyed.take(read);
    }
    if (keyed.first > keyed.last) {
        frames_ = { 0.0F };
    } else {
        frames_ = keyed.moving ? framesOver(keyed.first, keyed.last) : std::vector<float>{ keyed.first };
    }

    const node::ShapeNode::Sources sources = sourcesOf(bent_.stack, own, documents);
    const bool reading = std::ranges::any_of(sources, [](const node::ShapeNode::Source& source) { return source.item != 0; });
    for (const float frame : frames_) {
        deform::Stack made = bent_.stack;
        for (const auto& [path, curve] : curves_) {
            made.set(path, curve.sample(frame));
        }
        // each key is in range, but a curve can pass its keys between them
        stacks_.push_back(made.clamped());

        reads_.push_back(readAt(scene, reading ? scene.evaluate(frame) : evaluation::Evaluation(), sources));
    }

    graph_.set({ .item = mesh_, .value = node::ShapeNode::AUTHORED }, graph::Value::of(bent_.geometry));
    // the values the node reads are set and not made, so it cannot be in a cycle
    std::ignore = graph_.put({ boost::make_shared<node::ShapeNode>(mesh_, true, sources) });
}

/**
 **/
std::vector<Bending::Reads> Bending::readAt(const Scene& scene, const evaluation::Evaluation& evaluation, const node::ShapeNode::Sources& sources) const {
    std::vector<Reads> made;
    std::size_t next = 0;
    for (const deform::Deformer& deformer : bent_.stack.deformers()) {
        Reads& found = made.emplace_back();
        for (std::size_t count = deformer.kind->references(deformer).size(); count > 0; count--) {
            const node::ShapeNode::Source& source = sources[next++];
            if (source.item == 0) {
                found.emplace_back();
                continue;
            }
            const graph::Name name{ .item = source.item, .value = node::ShapeNode::valueOf(source.result) };
            switch (source.result) {
                case deform::Reference::Result::World:
                    found.emplace_back(std::pair(name, graph::Value::of(evaluation.placed(source.item))));
                    break;
                case deform::Reference::Result::Shape:
                    found.emplace_back(std::pair(name, graph::Value::of(evaluation.shape(*scene.mesh(source.item)).geometry)));
                    break;
                case deform::Reference::Result::Cage:
                    found.emplace_back(std::pair(name, graph::Value::of(evaluation.pose(*scene.item(source.item)))));
                    break;
            }
        }
    }
    return made;
}

/**
 **/
const Bending::Geometry& Bending::geometry() const noexcept {
    return bent_.geometry;
}

/**
 **/
const deform::Stack& Bending::stack() const noexcept {
    return bent_.stack;
}

/**
 **/
const Curves& Bending::curves() const noexcept {
    return curves_;
}

/**
 **/
const std::vector<float>& Bending::frames() const noexcept {
    return frames_;
}

/**
 **/
const deform::Stack& Bending::at(std::size_t frame) const {
    return stacks_[frame];
}

/**
 **/
bool Bending::moves(std::size_t place) const {
    const deform::Deformer& first = stacks_.front().deformers()[place];
    return first.on && (led_[place] ||
        std::ranges::any_of(stacks_, [&](const deform::Stack& stack) { return stack.deformers()[place].numbers != first.numbers; }));
}

/**
 **/
std::optional<glm::mat4> Bending::world(std::size_t place, std::size_t reference, std::size_t frame) const {
    const auto& read = reads_[frame][place][reference];
    if (!read || read->first.value != node::PlacedNode::OUTPUT) {
        return std::nullopt;
    }
    return read->second.as<evaluation::Placed>().world;
}

/**
 **/
Bending::Geometry Bending::shape(const deform::Stack& stack, std::size_t frame) {
    for (const Reads& reads : reads_[frame]) {
        for (const auto& read : reads) {
            if (read) {
                graph_.set(read->first, read->second);
            }
        }
    }
    graph_.set({ .item = mesh_, .value = node::StackNode::OUTPUT }, graph::Value::of(stack));
    return graph_.evaluate({ { .item = mesh_, .value = node::ShapeNode::OUTPUT } }, 0.0F).front().as<Geometry>();
}

};  // namespace v3d::editor::scene::exchange
