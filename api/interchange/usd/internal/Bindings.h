/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <pxr/base/vt/types.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usdGeom/mesh.h>

#include <cstddef>
#include <map>
#include <optional>

#include "Looks.h"

namespace v3d::interchange::usd::internal {

/**
 * Binds a stage's materials to the meshes that wear them.
 **/
class Bindings final {
 public:
    /**
     * @param looks the materials, which are written before anything is bound
     **/
    Bindings(const Scene& scene, const Looks& looks);

    /**
     * Bind the materials of a mesh's slots to its prim, or each to a materialBind subset of its
     * faces where they differ.
     *
     * @param prototype the prototype the prim is within, or an empty path. A reference carries
     *        no binding to a prim outside what it refers to, so each material is referred to by
     *        one within the prototype. A material the whole mesh wears is bound to each instance.
     **/
    void bind(const pxr::UsdGeomMesh& prim, const Mesh& mesh, const pxr::SdfPath& prototype) const;

    /**
     * Bind the material a whole mesh wears to an instance of it.
     **/
    void bindInstance(const pxr::UsdPrim& instance, const Mesh& mesh) const;

 private:
    /**
     * The faces that wear each material, by its index in the scene.
     **/
    using Faces = std::map<std::size_t, pxr::VtIntArray>;

    /**
     * The material a face of a mesh wears, or none.
     **/
    std::optional<std::size_t> wornBy(const Mesh& mesh, std::size_t face) const;

    /**
     * The material every face of a mesh wears, or none when they differ or any wears none.
     **/
    std::optional<std::size_t> wholeOf(const Mesh& mesh) const;

    static void bindTo(const pxr::UsdPrim& prim, const pxr::SdfPath& material);

    /**
     * Bind each material to a subset of a mesh's faces, in the order of its slots, which is the
     * order they are read back in.
     **/
    void bindFaces(const pxr::UsdGeomMesh& prim, const Mesh& mesh, const pxr::SdfPath& prototype, Faces faces) const;

    const Scene& scene_;
    const Looks& looks_;
};

};  // namespace v3d::interchange::usd::internal
