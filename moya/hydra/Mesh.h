/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/scene/build/Mesh.h>
#include <pxr/base/tf/token.h>
#include <pxr/imaging/hd/dataSource.h>
#include <pxr/pxr.h>

#include <cstddef>
#include <string>
#include <vector>

#include "Primvar.h"

#include <glm/mat4x4.hpp>

namespace v3d::moya::hydra {

/**
 * A mesh prim, as the scene index's mesh, primvars, xform, visibility, purpose and instancing
 * schemas give it.
 *
 * **A mesh is subdivided by its scheme**: `catmullClark`, UsdGeomMesh's default, `loop` or
 * `bilinear`. A mesh whose scheme is `none` is a mesh of flat faces. A scheme moya does not name
 * is subdivided by catmull-clark, and noted.
 *
 * **A left-handed mesh has each face turned round**, so that its corners wind counterclockwise
 * as moya's do, and its face-varying primvars are turned with them.
 *
 * **The holes of a mesh of flat faces are left out**, with their uniform and face-varying
 * primvars. A subdivision surface keeps them as its `holes`.
 *
 * **Its primvars keep their names and interpolation**, except that `points` is the mesh's `P`,
 * `normals` is `N`, `displayColor` is `Cs` and `displayOpacity` is `Os`. A subdivision surface
 * takes no normals, since its limit surface gives its own. A primvar moya cannot hold is noted
 * and left out.
 **/
struct Mesh {
    /** What places a mesh, and whether it is rendered. **/
    struct Placing {
        glm::mat4 transform { 1.0F };
        bool doubleSided { false };
        bool visible { true };
        /** Its purpose, as USD names it, `default` when it gives none. **/
        PXR_NS::TfToken purpose;
        /** Whether an instancer places it, rather than the mesh itself. **/
        bool instanced { false };

        bool operator==(const Placing & other) const = default;
    };

    /**
     * The faces kept and the corners of each, in the order the mesh is made with: every face but
     * the holes left out, and each face's corners turned round for a left-handed mesh.
     **/
    struct Order {
        std::vector<std::size_t> faces;
        std::vector<std::size_t> corners;
    };

    scene::build::Mesh shape;
    /** Its primvars other than its points. **/
    std::vector<Primvar> primvars;
    Placing placing;
    /** What was noted of the prim, as phrases about it. **/
    std::vector<std::string> notes;

    /** The mesh a prim's data source gives. **/
    static Mesh read(const PXR_NS::HdContainerDataSourceHandle & prim);
};

};  // namespace v3d::moya::hydra
