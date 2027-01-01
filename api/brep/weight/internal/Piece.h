/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <optional>
#include <vector>

#include "Editor.h"

#include <glm/vec3.hpp>

namespace v3d::brep::weight::internal {

/**
 * One mesh as it is weighed with others: its Part, once that has been checked.
 **/
struct Piece {
    /**
     * How far each joint is from each point of a mesh, by point and then by joint. A joint that
     * does not reach a point has nothing there.
     **/
    using Distances = std::vector<std::vector<std::optional<double>>>;

    Editor editor;

    /**
     * Where the mesh's points are, in the space the meshes share.
     **/
    std::vector<glm::vec3> positions;

    /**
     * For each joint, the mesh's group for it where that can change.
     **/
    std::vector<std::optional<Index>> free;

    /**
     * For each group, whether it is one of those.
     **/
    std::vector<bool> changes;
};

};  // namespace v3d::brep::weight::internal
