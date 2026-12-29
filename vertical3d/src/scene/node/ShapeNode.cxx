/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ShapeNode.h"

#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Kind.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Reference.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/Properties.h>

#include "PlacedNode.h"
#include "PoseNode.h"
#include "StackNode.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::node {

/**
 **/
const char* ShapeNode::valueOf(deform::Reference::Result result) noexcept {
    switch (result) {
        case deform::Reference::Result::World:
            break;
        case deform::Reference::Result::Shape:
            return OUTPUT;
        case deform::Reference::Result::Cage:
            return PoseNode::OUTPUT;
    }
    return PlacedNode::OUTPUT;
}

/**
 **/
ShapeNode::ShapeNode(unsigned int id, bool deformed, const Sources& sources) : Node(declare(id, deformed, sources)), deformed_(deformed), sources_(sources) {
}

/**
 **/
graph::Declaration ShapeNode::declare(unsigned int id, bool deformed, const Sources& sources) {
    graph::Declaration declaration{ .output = { .item = id, .value = OUTPUT }, .inputs = { { .from = { .item = id, .value = AUTHORED } } } };
    if (deformed) {
        declaration.inputs.push_back({ .from = { .item = id, .value = StackNode::OUTPUT } });
    }
    for (const Source& source : sources) {
        if (source.item != 0) {
            declaration.inputs.push_back({ .from = { .item = source.item, .value = valueOf(source.result) } });
        }
    }
    return declaration;
}

/**
 **/
std::vector<deform::Kind::Found> ShapeNode::found(const graph::Reads& reads) const {
    std::vector<deform::Kind::Found> made;
    made.reserve(sources_.size());
    std::size_t input = 2;      // after the geometry and the stack
    for (const Source& source : sources_) {
        deform::Kind::Found& one = made.emplace_back();
        if (source.item == 0) {
            continue;
        }
        if (source.result == deform::Reference::Result::World) {
            one.world = &reads.get<evaluation::Placed>(input).world;
        } else if (source.result == deform::Reference::Result::Shape) {
            one.shape = reads.get<Geometry>(input).get();
        } else if (const std::optional<item::lattice::Cage>& cage = reads.get<Pose>(input).cage) {
            one.cage = &*cage;
        }
        input++;
    }
    return made;
}

/**
 **/
graph::Value ShapeNode::compute(const graph::Reads& reads) const {
    const Geometry& authored = reads.get<Geometry>(0);
    if (!deformed_) {
        return reads.value(0);
    }
    const std::vector<deform::Deformer>& deformers = reads.get<deform::Stack>(1).deformers();
    if (std::ranges::none_of(deformers, &deform::Deformer::on)) {
        return reads.value(0);
    }

    std::vector<glm::vec3> points = deform::pointsOf(*authored);
    std::vector<deform::Kind::Found> found = this->found(reads);
    std::size_t next = 0;
    for (const deform::Deformer& deformer : deformers) {
        const std::size_t count = deformer.kind->references(deformer).size();
        if (found.size() < next + count) {
            found.resize(next + count);
        }
        if (deformer.on) {
            deformer.kind->apply({ .geometry = *authored, .deformer = deformer, .found = std::span(found).subspan(next, count) }, points);
        }
        next += count;
    }

    const Geometry shape = deform::moved(*authored, points);
    return graph::Value::of(shape, deform::bytesOf(*shape));
}

/**
 **/
bool ShapeNode::heavy() const noexcept {
    return deformed_;
}

};  // namespace v3d::editor::scene::node
