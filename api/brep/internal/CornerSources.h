/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Triangulation.h>

#include <vector>

#include <glm/vec3.hpp>

namespace v3d::brep::internal {

/**
 * Where the values a mesh's corners carry come from.
 *
 * It holds the normals asked for. It holds each vertex's averaged normal when vertex normals are
 * asked for, and each corner's normal when stored normals are. uvs and colors are the first UV
 * and colour attributes, or null when the mesh has none.
 **/
struct CornerSources {
    const BRep* mesh = nullptr;
    Normals normals = Normals::Face;
    std::vector<glm::vec3> averaged;
    std::vector<glm::vec3> stored;
    const Layer* uvs = nullptr;
    const Layer* colors = nullptr;
};

};  // namespace v3d::brep::internal
