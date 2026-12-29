/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Influence.h>
#include <api/interchange/mesh/Slot.h>
#include <api/interchange/Node.h>
#include <api/material/Id.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Baking.h"
#include "Bending.h"
#include "Deformed.h"
#include "Export.h"
#include "Keys.h"
#include "Skinned.h"

#include <glm/ext/quaternion_float.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange {

/**
 * Makes an interchange scene from a scene, its geometry once each, as exportScene() describes.
 * An exporter runs once.
 **/
class Exporter final {
 public:
    Exporter(const Scene& scene, const Baking& baking);

    Export run();

 private:
    /**
     * One part of an item that a curve drives, as one channel.
     *
     * paths names the properties it is made from. of gives its value in a pose, and is a sum of
     * those properties' values when exact holds, so a key's tangents follow from its slopes.
     **/
    struct Part final {
        v3d::interchange::Channel::Path path;
        std::vector<std::string> paths;
        std::function<glm::vec4(const Pose&)> of;
        bool exact;
    };

    /**
     * Half a turn about y, which takes +z to -z and keeps +y, as the importer turns a file's
     * camera or light.
     **/
    static glm::quat halfTurn();
    static v3d::interchange::Node::Order orderOf(item::Item::Order order);
    static v3d::interchange::Light lightOf(const item::Light::Emission& emission);
    v3d::interchange::Camera cameraOf(const item::Camera::Lens& lens) const;

    /**
     * Add an item's node, beneath the node of its parent when it has one.
     *
     * @param above the turn of the parent's node against the parent item, which the item's
     *        placement and keys are turned by
     **/
    std::size_t addNode(const item::Item& item, std::optional<std::size_t> parent, const glm::quat& above);

    /** A mesh made of a geometry, and the materials its slots had. **/
    struct Made final {
        std::vector<v3d::interchange::mesh::Slot> slots;
        std::size_t mesh;
    };

    /**
     * Add the scene's materials, each texture naming its file by its whole path.
     **/
    void addMaterials();

    /**
     * Note what a 2D joint's node leaves out: its shear, and what it does not inherit.
     **/
    void noteFlat(const item::flat::Joint& joint);

    /**
     * Give an item's node its mesh, with the weights of the mesh's targets and their keys.
     *
     * @param index the node's place in the scene, where it is put next
     **/
    void addMesh(const item::Mesh& item, std::size_t index, v3d::interchange::Node* node);

    /**
     * The index of the mesh an item shows, made the first time an item shows its geometry with its
     * materials, its targets and its influences. An item with a baked deformer has a mesh of its
     * own.
     **/
    std::size_t mesh(const item::Mesh& item, Deformed deformed, const std::vector<v3d::interchange::mesh::Influences>& influences);

    /**
     * Put what a mesh item's deformers do into what the format holds: a skin it can be written
     * with, and the rest baked beneath it.
     *
     * @param skinned set to the skin, or to nothing when there is none or it was baked
     **/
    Deformed deformed(const item::Mesh& item, std::optional<Skinned>* skinned);

    /**
     * Note where a skin that is written shows another shape in the format than in the editor.
     *
     * @param scaled whether a joint is scaled from where it was bound
     **/
    void noteMethod(const item::Mesh& item, const Skinned& skinned, bool scaled, Bending* bending);

    /**
     * Note the blend shapes that are written beneath a skin they run after, if there are any.
     *
     * @param written what was made of the deformers beneath the skin
     **/
    void noteBeneath(const item::Mesh& item, const Skinned& skinned, const Deformed& written, Bending* bending);

    /**
     * The end of a note that says how far off a written mesh is, in the scene's unit.
     **/
    std::string atMost(float distance) const;

    /**
     * Give each node of dressed_ its skin, once every joint has its node. Skins that are the same
     * are one.
     **/
    void addSkins();

    /**
     * A geometry as an interchange mesh with no slots, its faces wound counter-clockwise.
     *
     * @param first whether the geometry was not met before, so that what it leaves out is noted
     * once
     **/
    v3d::interchange::Mesh meshOf(const v3d::brep::BRep& geometry, const std::string& name, bool first);

    /**
     * The parts an item's curves can drive.
     *
     * @param own the item's node's turn against the item
     **/
    std::vector<Part> parts(const item::Item& item, const glm::quat& above, const glm::quat& own) const;

    /**
     * The channel of one part of an item, or none when no curve drives it.
     **/
    std::optional<v3d::interchange::Channel> channel(const item::Item& item, const Curves& curves, const Part& part) const;

    /**
     * A channel holding the part's curves' keys, or none when it cannot hold them exactly.
     *
     * @param moving the part's curves of more than one key
     **/
    std::optional<v3d::interchange::Channel> keyed(const item::Item& item, const Curves& curves, const Part& part, const Moving& moving) const;

    /**
     * A key's tangent in a channel that holds the part's curves' keys, in value per second.
     *
     * @param arriving the tangent the channel arrives at the key with, or else the one it leaves
     *        with
     **/
    glm::vec4 tangent(const item::Item& item, const Curves& curves, const Part& part, const Moving& moving, std::size_t key,
        bool arriving) const;

    /**
     * A channel holding the part's value at every frame from its first key to its last.
     **/
    v3d::interchange::Channel sampled(const item::Item& item, const Curves& curves, const Part& part, float first, float last) const;

    /**
     * The item's pose at a frame, from what it holds and the values its curves give it there.
     **/
    static Pose poseAt(const item::Item& item, const Curves& curves, float frame);

    /** A node whose mesh wears a skin. **/
    struct Dressed final {
        std::size_t node;
        std::string name;   /**< the skin's **/
        deform::Skinning::Method method;
        std::vector<Skinned::Joint> joints;
    };

    /**
     * What a skin is called: the name of the joint at the top of the first one's chain.
     **/
    std::string skeletonOf(const Skinned& skinned) const;

    const Scene& scene_;
    Baking baking_;
    float rate_;
    float aspect_;
    std::unordered_map<const v3d::brep::BRep*, std::vector<Made>> meshes_;
    std::unordered_set<const v3d::brep::BRep*> noted_;
    std::map<v3d::material::Id, std::size_t> materials_;
    std::vector<Dressed> dressed_;
    std::unordered_map<std::int64_t, std::size_t> nodes_;   // of each item, by its document id
    Export export_;
};

};  // namespace v3d::editor::scene::exchange
