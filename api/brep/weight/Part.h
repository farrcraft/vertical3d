/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <optional>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::brep::weight {

/**
 * One of several meshes that automatic() weighs as one.
 **/
struct Part {
    /**
     * The mesh, which is never null.
     **/
    BRep* mesh = nullptr;

    /**
     * Takes a point of the mesh to the space all the meshes share, where distances are measured.
     **/
    glm::mat4 placed{ 1.0F };

    /**
     * The vertices to change. A mesh with none still joins the others to each other.
     **/
    std::vector<Index> points;

    /**
     * The mesh's own weight group for each joint, in the order of the joints. A joint with nothing
     * has no share of this mesh's points.
     **/
    std::vector<std::optional<Index>> groups;

    /**
     * The groups of the mesh that are locked.
     **/
    std::vector<Index> locked;
};

};  // namespace v3d::brep::weight
