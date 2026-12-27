/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Channel.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <api/interchange/usd/internal/shape/ShapeReader.h>
#include <pxr/base/tf/token.h>
#include <pxr/base/vt/types.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/common.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usd/timeCode.h>
#include <pxr/usd/usdSkel/cache.h>

#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace v3d::interchange::usd::internal::skel {

/**
 * Reads UsdSkel's skeletons as nodes, and the meshes bound to them as wearing skins.
 *
 * A mesh can come before its skeleton in the stage, so each is kept as it is read, and finish()
 * gives the nodes their skins.
 **/
class SkelReader final {
 public:
    /**
     * @param rest the time the stage is read at
     * @param shapes tells the skeletons that are there for blend shapes alone, which are not read
     * @param notes gains a line for each thing left out
     **/
    SkelReader(const pxr::UsdStageRefPtr& stage, pxr::UsdTimeCode rest, const shape::ShapeReader& shapes, std::vector<std::string>* notes);

    /**
     * Make a node of each joint of a skeleton, with its place at rest and the keys of the
     * animation the skeleton is bound to. One that write() made for the joints of another
     * skeleton shares that one's nodes.
     *
     * @param above the node the joints are beneath, or none for the top of the scene
     **/
    void addJoints(const pxr::UsdPrim& skeleton, std::optional<std::size_t> above, Scene* scene);

    /**
     * @return the node of the joint that a prim was written to stand at, or nothing for any other
     *         prim
     **/
    std::optional<std::size_t> jointOf(const pxr::UsdPrim& prim) const;

    /**
     * Read the joints that move each point of a mesh.
     **/
    void addInfluences(const pxr::UsdPrim& source, Mesh* mesh) const;

    /**
     * Keep a mesh and the node that holds it.
     **/
    void wear(const pxr::UsdPrim& mesh, std::size_t node);

    /**
     * Give each node kept the skin its mesh wears, with the method the mesh names. A skin two nodes
     * wear is one.
     **/
    void finish(Scene* scene) const;

 private:
    /**
     * A skeleton's joints, and the node of each. One that write() added for points that follow no
     * joint has no node.
     **/
    struct Joints {
        pxr::VtTokenArray names;
        std::vector<std::optional<std::size_t>> nodes;
    };

    struct Worn {
        pxr::UsdPrim mesh;
        std::size_t node;
    };

    /**
     * The skeleton a mesh's points follow, or an invalid prim when none moves them.
     **/
    pxr::UsdPrim skeletonOf(const pxr::UsdPrim& mesh) const;

    /**
     * The joints a mesh's influences name, in their order: its own list, or else its skeleton's.
     **/
    pxr::VtTokenArray orderOf(const pxr::UsdPrim& mesh) const;

    /**
     * Whether a skeleton's joint is one write() added, which moves nothing of the scene's.
     **/
    static bool stands(const pxr::UsdPrim& skeleton, const pxr::TfToken& joint);

    /**
     * Each joint's place at rest from the joint above it: the skeleton's own, or as it was bound
     * when the skeleton gives none.
     **/
    pxr::VtMatrix4dArray restsOf(const pxr::UsdPrim& skeleton, const pxr::VtTokenArray& names) const;

    /**
     * Read the keys of a skeleton's joints. A part that stays at rest has none, and one that
     * stays anywhere else has one key.
     **/
    void addKeys(const pxr::UsdPrim& skeleton, const Joints& joints, Scene* scene) const;

    static void keep(Channel channel, Scene* scene);

    double perSecond_;
    pxr::UsdTimeCode rest_;
    const shape::ShapeReader& shapes_;
    std::vector<std::string>* notes_;
    pxr::UsdSkelCache cache_;
    std::map<pxr::SdfPath, Joints> skeletons_;
    std::vector<Worn> worn_;
};

};  // namespace v3d::interchange::usd::internal::skel
