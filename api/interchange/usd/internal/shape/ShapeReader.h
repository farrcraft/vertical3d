/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <pxr/base/gf/vec3f.h>
#include <pxr/base/vt/array.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdGeom/primvar.h>
#include <pxr/usd/usdSkel/animation.h>
#include <pxr/usd/usdSkel/blendShape.h>

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::usd::internal::shape {

/**
 * Reads how a stage's meshes deform: UsdSkel's blend shapes with their weights, and points keyed
 * over time.
 *
 * UsdSkel applies a blend shape only to a mesh bound to a skeleton, so an exporter gives a mesh
 * that has no skeleton a stand-in with one joint, which no animation moves. A stand-in makes no
 * node of the scene.
 **/
class ShapeReader final {
 public:
    /**
     * @param rest the time the stage is read at
     * @param notes gains a line for each thing left out, and for each mesh that deforms
     **/
    ShapeReader(const pxr::UsdStageRefPtr& stage, pxr::UsdTimeCode rest, std::vector<std::string>* notes);

    /**
     * @return whether a prim is there only for blend shapes to work: a stand-in skeleton, or an
     *         animation of a skeleton
     **/
    bool supports(const pxr::UsdPrim& prim) const;

    /**
     * @return whether a primvar binds its mesh to a skeleton
     **/
    static bool binds(const pxr::UsdGeomPrimvar& primvar);

    /**
     * Read a mesh's blend shapes as its targets. The mesh's faces run as the scene has them.
     **/
    void addTargets(const pxr::UsdGeomMesh& source, Mesh* mesh) const;

    /**
     * Read a mesh's points at each time the stage samples them. The values on its corners are in
     * the stage's order.
     **/
    void addPointKeys(const pxr::UsdGeomMesh& source, Mesh* mesh) const;

    /**
     * Read the weights of a mesh's targets into the node that holds it, with their keys.
     **/
    void addWeights(const pxr::UsdPrim& source, std::size_t node, Scene* scene) const;

 private:
    /**
     * The skeleton a mesh is bound to, when it is a stand-in.
     **/
    static std::optional<pxr::SdfPath> standInOf(const pxr::UsdPrim& mesh);

    /**
     * The animation that gives a mesh its weights: the one its skeleton is bound to, or else the
     * one the mesh is.
     **/
    static pxr::UsdSkelAnimation animationOf(const pxr::UsdPrim& mesh);

    /**
     * A blend shape's offsets, one for each point, from those it gives for some of them.
     *
     * @return the offsets, or nothing when they do not match the points they are for
     **/
    std::optional<std::vector<glm::vec3>> spread(const pxr::UsdSkelBlendShape& source, const pxr::VtArray<pxr::GfVec3f>& offsets, std::size_t points) const;

    /**
     * Offsets of the normals at each point as offsets of a mesh's normals, on their domain.
     *
     * @return the offsets, or nothing when the mesh's normals are on neither its points nor its
     *         corners
     **/
    static std::vector<glm::vec3> onNormals(const std::vector<glm::vec3>& offsets, const Mesh& mesh);

    /**
     * A mesh's normals at a time, or nothing when there is not one for each it has at rest.
     **/
    static std::vector<glm::vec3> normalsAt(const pxr::UsdGeomMesh& source, const Mesh& mesh, pxr::UsdTimeCode time);

    /**
     * @return whether a mesh has the points and faces at a time that it has at rest
     **/
    bool sameFaces(const pxr::UsdGeomMesh& source, pxr::UsdTimeCode time) const;

    double perSecond_;
    pxr::UsdTimeCode rest_;
    std::vector<std::string>* notes_;
    std::set<pxr::SdfPath> standIns_;
};

};  // namespace v3d::interchange::usd::internal::shape
