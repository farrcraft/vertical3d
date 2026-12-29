/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Reach.h"

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <vector>

namespace v3d::editor::command::weight {

/**
 **/
Reach Reach::selected(const scene::Scene& scene, const scene::item::Mesh& item) {
    using scene::item::Component;
    const scene::item::Components& chosen = scene.components();
    return { .vertices = chosen.of(item.id(), Component::Vertex), .edges = chosen.of(item.id(), Component::Edge), .faces = chosen.of(item.id(), Component::Face) };
}

/**
 **/
std::vector<v3d::brep::Index> Reach::points(const v3d::brep::BRep& mesh) const {
    std::vector<v3d::brep::Index> found = vertices;
    if (!edges.empty()) {
        // a half edge names the vertex it ends at, and the one before it ends where it starts
        std::vector<v3d::brep::Index> starts(mesh.edgeCount(), v3d::brep::INVALID_ID);
        for (v3d::brep::Index edge = 0; edge < mesh.edgeCount(); edge++) {
            if (const v3d::brep::Index next = mesh.edge(edge)->next(); next < starts.size()) {
                starts[next] = mesh.edge(edge)->vertex();
            }
        }
        for (const v3d::brep::Index edge : edges) {
            if (edge < starts.size()) {
                found.push_back(mesh.edge(edge)->vertex());
                found.push_back(starts[edge]);
            }
        }
    }
    for (const v3d::brep::Index face : faces) {
        if (face >= mesh.faceCount()) {
            continue;
        }
        for (const v3d::brep::Index edge : v3d::brep::faceLoop(mesh, face)) {
            found.push_back(mesh.edge(edge)->vertex());
        }
    }
    std::ranges::sort(found);
    const auto repeated = std::ranges::unique(found);
    found.erase(repeated.begin(), repeated.end());
    std::erase_if(found, [&mesh](v3d::brep::Index point) { return point >= mesh.vertexCount(); });
    return found;
}

};  // namespace v3d::editor::command::weight
