/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Triangles.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Triangulation.h>
#include <api/brep/Vertex.h>

#include <array>
#include <cstdint>

namespace v3d::editor::render {

Triangles Triangles::of(const v3d::brep::BRep& mesh) {
    Triangles made;
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        for (const std::array<v3d::brep::Index, 3>& triangle : v3d::brep::triangulateFace(mesh, face)) {
            for (const v3d::brep::Index corner : { triangle[0], triangle[2], triangle[1] }) {
                made.indices.push_back(static_cast<std::int32_t>(corner));
            }
        }
    }
    made.points.reserve(mesh.vertexCount());
    for (v3d::brep::Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        made.points.push_back(mesh.vertex(vertex)->point());
    }
    return made;
}

};  // namespace v3d::editor::render
