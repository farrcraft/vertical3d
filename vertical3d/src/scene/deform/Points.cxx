/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Points.h"

#include <api/brep/BRep.h>
#include <api/brep/Face.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Topology.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Influence.h>

#include <cstddef>
#include <string>
#include <type_traits>
#include <variant>
#include <vector>

#include "Targets.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::deform {

/**
 **/
std::vector<glm::vec3> pointsOf(const v3d::brep::BRep& geometry) {
    std::vector<glm::vec3> points;
    points.reserve(geometry.vertexCount());
    for (v3d::brep::Index vertex = 0; vertex < geometry.vertexCount(); ++vertex) {
        points.push_back(geometry.vertex(vertex)->point());
    }
    return points;
}

/**
 **/
boost::shared_ptr<const v3d::brep::BRep> moved(const v3d::brep::BRep& geometry, const std::vector<glm::vec3>& points) {
    const boost::shared_ptr<v3d::brep::BRep> shape = boost::make_shared<v3d::brep::BRep>(geometry);
    for (const std::string& target : targetsOf(geometry.attributes())) {
        removeTarget(&shape->attributes(), target);
    }
    releaseShape(&shape->attributes());
    std::vector<bool> turned(shape->faceCount(), false);
    for (v3d::brep::Index edge = 0; edge < shape->edgeCount(); ++edge) {
        const v3d::brep::Index face = shape->edge(edge)->face();
        const v3d::brep::Index vertex = shape->edge(edge)->vertex();
        if (face < turned.size() && points[vertex] != geometry.vertex(vertex)->point()) {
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
    return shape;
}

/**
 **/
std::size_t bytesOf(const v3d::brep::BRep& geometry) {
    std::size_t bytes = sizeof(v3d::brep::BRep) + (geometry.vertexCount() * sizeof(v3d::brep::Vertex)) +
        (geometry.edgeCount() * sizeof(v3d::brep::HalfEdge)) + (geometry.faceCount() * sizeof(v3d::brep::Face));
    for (const v3d::brep::Layer& layer : geometry.attributes().layers()) {
        bytes += std::visit([](const auto& values) {
            using Element = std::remove_cvref_t<decltype(values)>::value_type;
            std::size_t held = values.size() * sizeof(Element);
            if constexpr (std::is_same_v<Element, v3d::brep::weight::Influences>) {
                for (const v3d::brep::weight::Influences& point : values) {
                    held += point.size() * sizeof(v3d::brep::weight::Influence);
                }
            }
            return held;
        }, layer.values);
    }
    return bytes;
}

};  // namespace v3d::editor::scene::deform
