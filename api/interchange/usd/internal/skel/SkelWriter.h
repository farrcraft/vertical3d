/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Scene.h>
#include <api/interchange/usd/internal/shape/ShapeWriter.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usdGeom/xformable.h>

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "Motion.h"
#include "Rig.h"
#include "Rigs.h"

namespace v3d::interchange::usd::internal::skel {

/**
 * Writes a scene's skins as UsdSkel's skeletons, each with an animation and the meshes bound to
 * it.
 *
 * A joint of a skeleton is no prim. What a joint holds, and the nodes beneath it that are no
 * joints, are beneath a prim that stands where the joint does.
 **/
class SkelWriter final {
 public:
    /**
     * @param shapes writes the weights of the meshes that have targets as well
     * @param rate the stage's time codes a second
     **/
    SkelWriter(const Scene& scene, const Rigs& rigs, const Motion& motion, const shape::ShapeWriter& shapes, double rate);

    /**
     * Write each skeleton of a rig, and the animation they share beneath the first.
     *
     * @param paths where each goes, one for each of the rig's binds
     * @param codes the time codes the keys are sampled at
     **/
    void addSkeletons(const pxr::UsdStageRefPtr& stage, std::size_t rig, const std::vector<pxr::SdfPath>& paths, const std::vector<double>& codes);

    /**
     * Place the prim of a joint where the joint stands, and mark it as the joint's. The rig's
     * skeletons are written before it.
     **/
    void hang(const pxr::UsdGeomXformable& xformable, std::size_t node, const std::vector<double>& codes) const;

    /**
     * Write the influences of the mesh a node holds into its prim. finish() binds it.
     **/
    void dress(const pxr::UsdPrim& mesh, std::size_t node);

    /**
     * Bind each mesh to its skeleton, and make the lowest prim that holds a rig's skeletons and
     * all its meshes the root UsdSkel looks for them beneath. Every node is written before this.
     **/
    void finish(const pxr::UsdStageRefPtr& stage) const;

 private:
    static void addSkeleton(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const Rig& rig, const Rig::Bind& bind,
        const std::vector<pxr::GfMatrix4d>& rests);
    /**
     * Write the keys of a rig's joints and the weights of its meshes' targets.
     *
     * @return whether there was any to write
     **/
    bool addAnimation(const pxr::UsdStageRefPtr& stage, const pxr::SdfPath& path, const Rig& rig, const std::vector<double>& codes) const;

    const Scene& scene_;
    const Rigs& rigs_;
    const Motion& motion_;
    const shape::ShapeWriter& shapes_;
    double rate_;
    std::map<std::size_t, std::vector<pxr::SdfPath>> skeletons_;   /**< the skeletons of each rig, by its place **/
    std::map<std::size_t, pxr::SdfPath> meshes_;                   /**< the mesh prim of each node that wears a skin **/
};

};  // namespace v3d::interchange::usd::internal::skel
