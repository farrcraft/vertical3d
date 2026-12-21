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
#include <api/interchange/Node.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Export.h"
#include "Properties.h"
#include "Scene.h"

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene {

/**
 * The curves of more than one key that drive one part of an item, each by its path.
 **/
using Moving = std::vector<std::pair<std::string, const v3d::animation::Curve*>>;

/**
 * Makes an interchange scene from a scene, its geometry once each, as exportScene() describes.
 * An exporter runs once.
 **/
class Exporter final {
 public:
    explicit Exporter(const Scene& scene);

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

    /**
     * The index of a geometry's mesh, made the first time an item names it.
     **/
    std::size_t mesh(const boost::shared_ptr<v3d::brep::BRep>& geometry, const std::string& name);

    /**
     * A geometry as an interchange mesh, its faces wound counter-clockwise.
     **/
    v3d::interchange::Mesh meshOf(const v3d::brep::BRep& geometry, const std::string& name);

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

    const Scene& scene_;
    float rate_;
    float aspect_;
    std::unordered_map<const v3d::brep::BRep*, std::size_t> meshes_;
    Export export_;
};

};  // namespace v3d::editor::scene
