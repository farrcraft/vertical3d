/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <vector>

namespace v3d::editor::command::weight {

/**
 * Parts of a mesh, whose points a change of weights is to.
 **/
struct Reach final {
    std::vector<v3d::brep::Index> vertices{};
    std::vector<v3d::brep::Index> edges{};      /**< half edges, each of which brings both its ends **/
    std::vector<v3d::brep::Index> faces{};

    /**
     * @return the parts of a mesh item that are selected
     **/
    static Reach selected(const scene::Scene& scene, const scene::item::Mesh& item);

    /**
     * @return the points of the parts, rising and each once. A part the mesh does not hold gives
     *         none
     **/
    std::vector<v3d::brep::Index> points(const v3d::brep::BRep& mesh) const;
};

};  // namespace v3d::editor::command::weight
