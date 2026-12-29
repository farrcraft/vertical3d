/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/build/Built.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <api/interchange/WeightKeys.h>
#include <vertical3d/src/scene/exchange/Import.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace v3d::editor::scene::exchange::shape {

/**
 * Gives the meshes of an import their blend shapes: a target of the geometry for each of a mesh's
 * targets, and a blend shape of the item for each of its node's weights.
 **/
class Shapes final {
 public:
    /**
     * @param scene the file's scene, which outlives this
     * @param notes gains a line for each target that cannot be added, which its nodes then do not
     *        blend with. It outlives this too
     **/
    Shapes(const v3d::interchange::Scene& scene, std::vector<std::string>* notes);

    /**
     * Give a mesh that was built its targets.
     **/
    void add(std::size_t mesh, const v3d::brep::build::Built& built);

    /**
     * Give each item of a mesh with targets its blend shapes, once the meshes have their targets. A
     * weight whose keys all hold one value has that value and no curve, because a file keys every
     * weight of a node when it keys one.
     *
     * @param meshOf the mesh item of each node, or none
     * @param rate the frames a second of the timeline the keys go on
     * @param import what the items are in. It gains the blend shapes, and a note for each node
     *        whose weights or keys cannot be used as they are
     **/
    void blend(const std::vector<std::optional<std::size_t>>& meshOf, float rate, Import* import) const;

 private:
    /**
     * The keys a file has for the weights of a node, or null when it has none that fit its mesh.
     **/
    const v3d::interchange::WeightKeys* keysOf(std::size_t node) const;

    /**
     * The blend shape a node has for one target of its mesh.
     *
     * @param keys the node's keyed weights, or null
     * @param past set when a weight is outside what a blend shape holds
     **/
    Import::Blend weighed(const v3d::interchange::Node& node, float rate, const v3d::interchange::WeightKeys* keys, std::size_t target, bool* past) const;

    const v3d::interchange::Scene& scene_;
    std::vector<std::string>* notes_;
    std::vector<std::vector<bool>> added_;  // by mesh and then target, whether the geometry has it
};

};  // namespace v3d::editor::scene::exchange::shape
