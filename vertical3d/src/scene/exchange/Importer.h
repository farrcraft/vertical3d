/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Curve.h>
#include <api/brep/BRep.h>
#include <api/brep/Layer.h>
#include <api/brep/build/Polygons.h>
#include <api/interchange/Camera.h>
#include <api/interchange/Channel.h>
#include <api/interchange/Curves.h>
#include <api/interchange/Light.h>
#include <api/interchange/Mesh.h>
#include <api/interchange/mesh/Attribute.h>
#include <api/interchange/Node.h>
#include <api/interchange/Scene.h>
#include <vertical3d/src/scene/exchange/Import.h>
#include <vertical3d/src/scene/item/Camera.h>
#include <vertical3d/src/scene/item/Curve.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Light.h>
#include <vertical3d/src/scene/item/Mesh.h>

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "cutout/Figures.h"
#include "Into.h"
#include "shape/Shapes.h"
#include "Skins.h"

#include <boost/shared_ptr.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::exchange {

/**
 * Builds a scene's items, its meshes once each, as importScene() describes. An importer runs
 * once.
 **/
class Importer final {
 public:
    Importer(const v3d::interchange::Scene& scene, const Into& into);

    Import run();

 private:
    static constexpr std::array<const char*, 3> AXES{ "x", "y", "z" };

    /**
     * Half a turn about y, which takes +z to -z and keeps +y: the turn between the way an editor
     * camera or light points and the way a file's does.
     **/
    static glm::quat halfTurn();
    /**
     * A file's perspective angle runs from the bottom of the picture to the top, and the editor's
     * across the shorter side, as item::acrossShorter() turns it.
     **/
    static item::Camera::Lens lensOf(const v3d::interchange::Camera& camera);
    static item::Light::Emission emissionOf(const v3d::interchange::Light& light);
    static item::Item::Order orderOf(v3d::interchange::Node::Order order);

    /**
     * The turn of a node's parent's item against the parent node's frame, which the node's own
     * placement and keys are turned back by.
     **/
    glm::quat parentCorrection(const v3d::interchange::Node& node) const;

    std::size_t addNode(const v3d::interchange::Node& node, std::size_t index, const std::vector<std::size_t>& itemOf);

    /**
     * A curve item holding a node's curves. Curves a file holds are ones its tool draws, so the
     * item renders, at the file's width when it gives one that is valid. A curve the editor cannot
     * draw is left out, and a note says why.
     **/
    boost::shared_ptr<v3d::editor::scene::item::Curve> curves(const v3d::interchange::Curves& read);

    /**
     * A camera with the lens of a file's. One the editor cannot use leaves a new camera's, and a
     * note.
     **/
    boost::shared_ptr<item::Item> camera(const v3d::interchange::Camera& source);

    /**
     * A light that shines as a file's does. A value the editor cannot use leaves a new light's, and
     * a note.
     **/
    boost::shared_ptr<item::Item> light(const v3d::interchange::Light& source);

    static bool turned(const item::Item& item);

    /**
     * What a 2D joint of a rig goes beneath, which is made first when it is a figure that no node
     * stands for.
     **/
    std::size_t aboveJoint(std::size_t node, const std::optional<std::size_t>& parent);

    std::size_t add(const boost::shared_ptr<item::Item>& item, std::optional<std::size_t> parent);

    /**
     * A mesh's geometry, built the first time a node asks for it, or null when it cannot be.
     **/
    boost::shared_ptr<v3d::brep::BRep> mesh(std::size_t index);

    /**
     * The material of each slot of a mesh of the file that its geometry has.
     **/
    item::Mesh::Mapping wornOn(std::size_t index) const;

    /**
     * Give a built mesh a file's slots. The number of each face's slot is on its corners, in the
     * MATERIAL layer, and goes onto the faces.
     **/
    void addSlots(const v3d::interchange::Mesh& source, v3d::brep::BRep* mesh);

    /**
     * A file's mesh as polygons to build, its normals, UV sets, colours and other attributes
     * spread onto its corners. The number of each face's slot is spread onto them too, in the
     * MATERIAL layer, so that no two triangles in different slots are joined. The first UV set is
     * named UV and the first colour COLOR, and the others keep the file's names. An attribute that
     * does not hold one value for each part of its domain, or whose name another has, is left out
     * with a note.
     *
     * @param onPoints receives the name of each colour or other attribute the file holds on its
     *        points or for the whole mesh, which goes back onto the points once the mesh is built
     **/
    v3d::brep::build::Polygons polygonsOf(const v3d::interchange::Mesh& source, std::vector<std::string>* onPoints);

    /**
     * What an attribute is put onto the corners of a mesh's polygons with. It holds the mesh, the
     * face of each corner, the names the layers already have, the polygons, and the names of the
     * layers that go back onto the points.
     **/
    struct Corners {
        const v3d::interchange::Mesh& source;
        const std::vector<std::size_t>& faceOf;
        std::set<std::string, std::less<>>* taken;
        v3d::brep::build::Polygons* polygons;
        std::vector<std::string>* onPoints;
    };

    /**
     * Put an attribute onto the corners of the polygons under a name, or note that it is left
     * out when it does not hold one value for each part or another layer has the name. One that
     * is not a UV set and that the file holds on its points or for the whole mesh is named in
     * onPoints.
     **/
    template <typename T>
    void addCorners(const Corners& corners, const v3d::interchange::mesh::Attribute<T>& attribute, std::string_view name, v3d::brep::Type type);

    void addChannel(const v3d::interchange::Channel& channel, std::size_t item);

    /**
     * One property of a lens or an emission that a channel of a node's camera or light drives.
     * Its value is the sum of the channel's numbers by weights, or the angle across the
     * picture's shorter side of a yfov when angle holds.
     **/
    struct Driven final {
        const char* path;
        glm::vec4 weights;
        bool angle;
    };

    /**
     * The properties a channel on a camera or a light drives, or none for a placement's.
     **/
    static std::vector<Driven> drivenBy(v3d::interchange::Channel::Path path);

    /**
     * How much a property changes for a change of each of the channel's numbers, at a value.
     **/
    static glm::vec4 gradient(const Driven& driven, const glm::vec4& read, float aspect);

    /**
     * The keys of each property a channel on a camera or a light drives, in the order of driven.
     **/
    std::vector<std::vector<v3d::animation::Curve::Key>> propertyKeys(const v3d::interchange::Channel& channel,
        const std::vector<Driven>& driven, float aspect) const;

    /**
     * Note the item a node's mesh, camera or light became.
     **/
    void remember(const item::Item& item, std::size_t node, std::size_t made);

    /**
     * Curves on a camera's lens or a light's emission from a channel of its node's camera or
     * light. A file's yfov becomes the lens's angle across the shorter side as lensOf() turns it,
     * and its tangents with it.
     **/
    void addPropertyChannel(const v3d::interchange::Channel& channel);

    const v3d::interchange::Scene& scene_;
    float rate_;
    std::vector<boost::shared_ptr<v3d::brep::BRep>> meshes_;
    std::vector<bool> built_;
    std::vector<glm::quat> corrections_;
    /**
     * The item each node's mesh, camera and light became, by node.
     **/
    std::vector<std::optional<std::size_t>> meshOf_;
    std::vector<std::optional<std::size_t>> cameraOf_;
    std::vector<std::optional<std::size_t>> lightOf_;
    Import import_;
    Skins skins_;           // notes what it leaves out in import_, which is made first
    shape::Shapes shapes_;  // as skins_ does
    cutout::Figures figures_;   // as skins_ does
};

};  // namespace v3d::editor::scene::exchange
