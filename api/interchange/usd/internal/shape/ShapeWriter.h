/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Mesh.h>
#include <api/interchange/Scene.h>
#include <pxr/usd/sdf/path.h>
#include <pxr/usd/usd/prim.h>
#include <pxr/usd/usdGeom/mesh.h>
#include <pxr/usd/usdSkel/animation.h>

#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace v3d::interchange::usd::internal::shape {

/**
 * Writes how a scene's meshes deform: targets as UsdSkel's blend shapes, each node's weights as an
 * animation, and keyed points as samples of the mesh's points and normals.
 *
 * UsdSkel applies a blend shape only beneath a skeleton's root, to a mesh bound to a skeleton. A
 * mesh with targets that follows no skeleton is therefore bound to a stand-in with one joint,
 * which nothing moves.
 **/
class ShapeWriter final {
 public:
    /**
     * A node whose weights an animation plays, and the name the animation has for each target of
     * its mesh.
     **/
    struct Player {
        std::size_t node = 0;
        std::vector<std::string> names;
    };

    /**
     * @param rate the stage's time codes a second
     * @param notes gains a line for each thing the stage cannot hold
     **/
    ShapeWriter(const Scene& scene, double rate, std::vector<std::string>* notes);

    /**
     * Whether a mesh is written with blend shapes: it has targets, and no keyed points, which a
     * reader cannot be relied on to play together with them.
     **/
    static bool blends(const Mesh& mesh);

    /**
     * Write a mesh's normals, targets and keyed points into its prim, whose points and faces are
     * written. The normals are on the points where every corner of a point agrees at every time.
     *
     * @param names the name an animation plays each target by, or nothing for the targets' own
     * @param lit whether the mesh has normals, with one for each part of their domain
     * @param taken the names no blend shape's prim can have, which gain each it is given
     **/
    void write(const pxr::UsdGeomMesh& prim, const Mesh& mesh, const std::vector<std::string>& names, bool lit, std::set<std::string>* taken) const;

    /**
     * Write the stand-in skeleton at a path, and bind a mesh to it.
     **/
    static void addSkeleton(const pxr::UsdPrim& mesh, const pxr::SdfPath& path);

    /**
     * Write a node's weights as an animation at a path, and bind it to what is beneath a prim.
     * Keyed weights are sampled at each of some time codes.
     **/
    void animate(const pxr::UsdPrim& prim, const pxr::SdfPath& path, std::size_t node, const std::vector<double>& codes) const;

    /**
     * Write the weights of some nodes as the blend shapes of an animation, sampled at each of
     * some time codes when any is keyed.
     **/
    void play(const pxr::UsdSkelAnimation& animation, const std::vector<Player>& players, const std::vector<double>& codes) const;

    /**
     * Note the keyed weights that match no mesh of their node, which are not written.
     **/
    void noteUnheld() const;

 private:
    /**
     * A time as a code. One within a thousandth of a frame of a frame is that frame's, since a
     * frame number over the rate does not come back whole when multiplied by it.
     **/
    double codeOf(float seconds) const;

    /**
     * Write a mesh's normals, at rest and at each time its points are keyed.
     *
     * @return whether they are on its points
     **/
    bool addNormals(const pxr::UsdGeomMesh& prim, const Mesh& mesh) const;

    void addPointKeys(const pxr::UsdGeomMesh& prim, const Mesh& mesh) const;

    /**
     * @param smooth whether the normals are on the points, the only ones a blend shape turns
     **/
    void addTargets(const pxr::UsdGeomMesh& prim, const Mesh& mesh, const std::vector<std::string>& names, bool smooth, std::set<std::string>* taken) const;

    const Scene& scene_;
    double rate_;
    std::vector<std::string>* notes_;
};

};  // namespace v3d::interchange::usd::internal::shape
