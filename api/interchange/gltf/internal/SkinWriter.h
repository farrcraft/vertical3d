/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/interchange/rig/write/Buffer.h>
#include <api/interchange/rig/write/SkeletonConstraints.h>
#include <api/interchange/rig/write/Weighed.h>
#include <api/interchange/Scene.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include <boost/json.hpp>

namespace v3d::interchange::gltf::internal {

/**
 * Writes the skins of a scene's nodes, and the influences of the meshes that wear them.
 *
 * glTF places a skinned mesh by its joints alone, so the writer adds four things a scene does not
 * need, each marked as Marks.h names them:
 *
 * - A joint for the node that holds the mesh, bound where the node stands, for points with no
 *   influence. glTF gives such a point no place of its own.
 * - A node at the top of the scene that holds the mesh and the skin, when the node of the scene has
 *   a parent or a placement. glTF ignores both for a skinned mesh, and the validator warns of them.
 * - One node above the joints of a skin that have no ancestor in common, since glTF requires one.
 * - Joints at the end of the first skin, for what the scene's constraints name and the skin does
 *   not. No point follows them. A game reads the constraints with that skin, and they name only
 *   its joints.
 **/
class SkinWriter final {
 public:
    /**
     * @param buffer where the matrices are written, which outlives the writer
     **/
    SkinWriter(const Scene& scene, rig::write::Buffer* buffer);

    /**
     * Work out which nodes wear the skins they name. This comes before any other call.
     *
     * @param notes gains a line for each skin that does not fit its node, is worn by none, or whose
     *        points lose an influence
     **/
    void plan(std::vector<std::string>* notes);

    /**
     * Put the joints of a skin that something else writes beneath one node, when they have no
     * ancestor in common. This comes before place().
     *
     * @param joints the joints, by their nodes in the scene
     **/
    void join(const std::vector<std::size_t>& joints);

    /**
     * @param mesh the mesh's index in the scene
     * @return the four largest influences of the point at each of the mesh's corners, with weights
     *         that sum to one, or nothing when no node wears a skin with it
     **/
    std::optional<rig::write::Weighed> weigh(std::size_t mesh) const;

    /**
     * Write the skins, and give each to a node that holds its mesh.
     *
     * @param constraints the constraints that are written with the first skin. All of them are
     *        refused when no skin can hold them
     * @param nodes the document's nodes, one for each of the scene's in its order, to which the
     *        nodes the writer adds are added
     * @param roots the nodes at the top of the scene
     * @param document gains the skins
     **/
    void place(rig::write::SkeletonConstraints* constraints, boost::json::array* nodes, boost::json::array* roots, boost::json::object* document);

    /**
     * @return the node of the document that holds the mesh of a node of the scene
     **/
    std::size_t holderOf(std::size_t node) const;

    /**
     * @return the scene's nodes that are the joints of the first skin a game meets, in its order,
     *         or none when no skin is written
     **/
    std::vector<std::size_t> skeleton() const;

 private:
    /** The joints a short can number, less the one the writer adds. **/
    static constexpr std::size_t MOST_JOINTS = 65535;

    /**
     * What the skins worn with one mesh have in common. count is the least number of joints any
     * has, which is the place of the writer's own joint, and still whether they have one.
     **/
    struct Dressed {
        std::size_t count = 0;
        bool still = false;
    };

    /**
     * @return the skin a node wears once it is written: its joints' nodes in order
     **/
    std::vector<std::size_t> jointsOf(std::size_t node) const;

    /**
     * @return what tells the skin a node wears once it is written from every other
     **/
    std::vector<std::size_t> keyOf(std::size_t node) const;

    /**
     * Find the skin a game meets first, and the joints it lacks that the constraints need.
     *
     * @param wearers the nodes that wear a skin that is written
     * @param stays whether a node holds its own mesh in the document, rather than one the writer
     *        adds after every other at the top of the scene
     * @param moved the nodes whose place is keyed
     **/
    void choose(const std::vector<std::size_t>& wearers, const std::function<bool(std::size_t)>& stays, const std::set<std::size_t>& moved,
        rig::write::SkeletonConstraints* constraints);

    std::size_t topOf(std::size_t node) const;

    bool hidden(std::size_t node) const;

    /**
     * Put a node in the place of the tops that were gathered.
     *
     * @param above the node's index in the document
     * @return the tops it stands for
     **/
    boost::json::array replaceGathered(std::size_t above, boost::json::array* roots) const;

    /**
     * @return the index of the skin of a node in the document, which is written for the first node
     *         that wears it
     **/
    std::size_t skinFor(std::size_t node, boost::json::array* skins);

    const Scene& scene_;
    rig::write::Buffer* buffer_;
    std::map<std::size_t, Dressed> dressed_;
    std::vector<bool> worn_;
    std::set<std::size_t> gathered_;  /**< the tops of the scene to put beneath one node **/
    std::map<std::size_t, std::size_t> holders_;
    std::optional<std::size_t> first_;  /**< the node that wears the first skin a game meets **/
    std::vector<std::size_t> added_;    /**< the joints that skin is given for the constraints **/
    /** The skins written, by the scene's skin, the added joint's place and the joint's node. **/
    std::map<std::vector<std::size_t>, std::size_t> written_;
};

};  // namespace v3d::interchange::gltf::internal
