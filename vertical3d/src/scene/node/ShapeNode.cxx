/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ShapeNode.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/graph/Declaration.h>
#include <vertical3d/src/scene/graph/Node.h>
#include <vertical3d/src/scene/graph/Reads.h>
#include <vertical3d/src/scene/graph/Value.h>

#include "StackNode.h"

#include <algorithm>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::node {

/**
 **/
ShapeNode::ShapeNode(unsigned int id, bool deformed) : Node(declare(id, deformed)), deformed_(deformed) {
}

/**
 **/
graph::Declaration ShapeNode::declare(unsigned int id, bool deformed) {
    graph::Declaration declaration{ .output = { .item = id, .value = OUTPUT }, .inputs = { { .from = { .item = id, .value = AUTHORED } } } };
    if (deformed) {
        declaration.inputs.push_back({ .from = { .item = id, .value = StackNode::OUTPUT } });
    }
    return declaration;
}

/**
 **/
graph::Value ShapeNode::compute(const graph::Reads& reads) const {
    const Geometry& authored = reads.get<Geometry>(0);
    if (!deformed_) {
        return graph::Value::of(authored);
    }
    const std::vector<deform::Deformer>& deformers = reads.get<deform::Stack>(1).deformers();
    if (std::ranges::none_of(deformers, &deform::Deformer::on)) {
        return graph::Value::of(authored);
    }

    std::vector<glm::vec3> points;
    points.reserve(authored->vertexCount());
    for (v3d::brep::Index vertex = 0; vertex < authored->vertexCount(); ++vertex) {
        points.push_back(authored->vertex(vertex)->point());
    }
    for (const deform::Deformer& deformer : deformers) {
        if (deformer.on) {
            deformer.kind->apply({ .geometry = *authored, .numbers = deformer.numbers }, points);
        }
    }

    const boost::shared_ptr<v3d::brep::BRep> shape = boost::make_shared<v3d::brep::BRep>(*authored);
    std::vector<bool> turned(shape->faceCount(), false);
    for (v3d::brep::Index edge = 0; edge < shape->edgeCount(); ++edge) {
        const v3d::brep::Index face = shape->edge(edge)->face();
        const v3d::brep::Index vertex = shape->edge(edge)->vertex();
        if (face < turned.size() && points[vertex] != authored->vertex(vertex)->point()) {
            turned[face] = true;
        }
    }
    for (v3d::brep::Index vertex = 0; vertex < shape->vertexCount(); ++vertex) {
        shape->vertex(vertex)->point(points[vertex]);
    }
    for (v3d::brep::Index face = 0; face < shape->faceCount(); ++face) {
        // a face squashed flat has no normal, and keeps the one it had
        const glm::vec3 normal = turned[face] ? v3d::brep::newellNormal(*shape, face) : glm::vec3(0.0F);
        if (normal != glm::vec3(0.0F)) {
            shape->face(face)->normal(normal);
        }
    }
    return graph::Value::of(Geometry(shape));
}

};  // namespace v3d::editor::scene::node
