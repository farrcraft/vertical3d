/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Neighbours.h"

#include <api/brep/BRep.h>
#include <api/brep/HalfEdge.h>
#include <api/brep/Index.h>

#include <vector>

namespace v3d::brep::weight::internal {

/**
 **/
std::vector<std::vector<Index>> neighbours(const BRep& mesh, const std::vector<Index>& points) {
    std::vector<bool> chosen(mesh.vertexCount(), false);
    for (const Index point : points) {
        chosen[point] = true;
    }
    std::vector<std::vector<Index>> beside(mesh.vertexCount());
    std::vector<bool> seen(mesh.fullEdgeCount(), false);
    for (Index edge = 0; edge < mesh.edgeCount(); edge++) {
        // the next half edge in a loop starts at the vertex this one ends at
        const HalfEdge* next = mesh.edge(mesh.edge(edge)->next());
        if (next == nullptr || seen[next->fullEdge()]) {
            continue;
        }
        seen[next->fullEdge()] = true;
        const Index from = mesh.edge(edge)->vertex();
        const Index to = next->vertex();
        if (chosen[from]) {
            beside[from].push_back(to);
        }
        if (chosen[to]) {
            beside[to].push_back(from);
        }
    }
    return beside;
}

};  // namespace v3d::brep::weight::internal
