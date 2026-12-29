/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/build/Built.h>
#include <api/interchange/Scene.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Import.h"

namespace v3d::editor::scene::exchange {

/**
 * Makes joints, weight groups and skins of the skins a file's nodes wear.
 *
 * A geometry has a weight group for each joint of the skins its mesh is worn with, in the order of
 * the skin's joints and with their names. Two nodes that show one mesh with two skins therefore
 * share the groups, and each item's skin binds them to joints of its own. The groups have the names
 * of the first skin's joints.
 **/
class Skins final {
 public:
    /**
     * @param scene the file's scene, which outlives this
     * @param notes gains a line for each node with a skin that does not fit its mesh or the scene,
     *        whose mesh is then not skinned
     **/
    Skins(const v3d::interchange::Scene& scene, std::vector<std::string>* notes);

    /**
     * @return whether any skin names a node, which makes it a joint
     **/
    bool joint(std::size_t node) const;

    /**
     * @return whether a node wears a skin on a mesh
     **/
    bool worn(std::size_t mesh) const;

    /**
     * Give a mesh that was built its weight groups, and each point its share of the joints that
     * move it. Its shares sum to one.
     **/
    void weigh(std::size_t mesh, const v3d::brep::build::Built& built) const;

    /**
     * Give each item of a skinned mesh its skin.
     *
     * @param itemOf the item each node became
     * @param meshOf the mesh item of each node, or none
     * @param import what the items are in. It gains the skins, and a note for each joint that
     *        moves nothing: one whose matrix is not finite, and one a cut-out rig has
     **/
    void follow(const std::vector<std::size_t>& itemOf, const std::vector<std::optional<std::size_t>>& meshOf, Import* import) const;

 private:
    /**
     * The name of each weight group of a mesh, no two alike.
     **/
    std::vector<std::string> groupsOf(std::size_t mesh) const;

    const v3d::interchange::Scene& scene_;
    std::vector<bool> joints_;                      // by node, whether a skin names it
    std::vector<bool> wearers_;                     // by node, whether it wears a skin that fits
    std::vector<std::vector<std::size_t>> skins_;   // by mesh, the skins it is worn with
};

};  // namespace v3d::editor::scene::exchange
