/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/Scene.h>

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Rig.h"

#include <glm/ext/matrix_double4x4.hpp>

namespace v3d::interchange::usd::internal::skel {

/**
 * The skeletons a scene's skins are written as, worked out before any of the stage is.
 *
 * Joints beneath one topmost joint are one rig, and so are those of several when a skin names
 * joints of each. A rig holds the nodes between its joints as well, since a joint of UsdSkel is
 * beneath joints alone.
 **/
class Rigs final {
 public:
    /**
     * @param notes gains a line for each skin that cannot be written
     **/
    Rigs(const Scene& scene, std::vector<std::string>* notes);

    const std::vector<Rig>& all() const noexcept;

    /**
     * @return the rig a node is a joint of, or nothing when it is no joint
     **/
    std::optional<std::size_t> rigOf(std::size_t node) const;

    /**
     * @return how a node's mesh follows a rig, or null when the node wears no skin that is written
     **/
    const Rig::Dress* dressOf(std::size_t node) const;

    /**
     * Whether a joint needs a prim as well, which stands where the joint does. It does when it
     * holds something, is hidden, or has a node beneath it that is no joint of its rig.
     **/
    bool hangs(std::size_t node) const;

    /**
     * The nearest node above a joint that has a prim: a joint of its rig, or the rig's parent.
     **/
    std::optional<std::size_t> above(std::size_t node) const;

    /**
     * A node's parent. A parent comes before its children, and a node that says otherwise is at
     * the top.
     **/
    std::optional<std::size_t> parentOf(std::size_t node) const;

 private:
    /**
     * The nearest node two nodes are both beneath, or are. Nothing stands for the top of the
     * scene.
     **/
    std::optional<std::size_t> meet(std::optional<std::size_t> one, std::optional<std::size_t> other) const;

    /**
     * Take out each wearer with a matrix that has no inverse, with a note.
     **/
    void refuse(std::vector<bool>* worn, std::vector<std::string>* notes) const;

    /**
     * Sort the nodes the skins name, and those between them, into rigs.
     **/
    void group(const std::vector<bool>& worn);

    /**
     * The nodes of the rig that some wearers share.
     *
     * @param parent set to the node the rig is beneath
     **/
    std::set<std::size_t> spread(const std::vector<std::size_t>& wearers, std::optional<std::size_t>* parent) const;

    /**
     * Whether a mesh has a point that follows no joint.
     **/
    bool stands(std::size_t wearer) const;

    /**
     * Give a rig its bones, the nodes in their order.
     **/
    void addBones(std::size_t rig, const std::set<std::size_t>& nodes);

    /**
     * Give a rig the joint the points of a wearer that follow none are to follow, with one for
     * each node between it and the rig.
     *
     * @return its place among the bones
     **/
    std::size_t addStand(std::size_t rig, std::size_t wearer);

    std::size_t addBone(std::size_t rig, const std::string& name, const Rig::Bone& bone);

    /**
     * Bind a wearer to its rig, by a bind the rig has where its joints stood as the skin has
     * them, and by a new one otherwise.
     **/
    void bind(std::size_t wearer);

    /**
     * Where a node stands in the scene at rest.
     **/
    glm::dmat4 standing(std::size_t node) const;

    const Scene& scene_;
    std::vector<Rig> rigs_;
    std::vector<std::set<std::string>> taken_;   /**< the paths of each rig's bones **/
    std::map<std::size_t, std::size_t> members_;  /**< the rig of each node that is a joint **/
    std::map<std::size_t, std::size_t> bones_;    /**< the place of each such node among its rig's bones **/
    std::map<std::size_t, Rig::Dress> dresses_;
    std::set<std::size_t> hanging_;
};

};  // namespace v3d::interchange::usd::internal::skel
