/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <functional>
#include <string>
#include <vector>

#include "Command.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

/**
 * A change to the attribute values of meshes, which leaves their parts alone.
 *
 * It holds each mesh's attributes from before the change and from after it, and undo and redo
 * put one or the other back whole. No part is renumbered, so the component selection is kept.
 * The change has already been made when the command is made.
 **/
class Attribute final : public Command {
 public:
    /** One mesh, and its attributes before the change and after it. **/
    struct Change {
        boost::shared_ptr<v3d::brep::BRep> mesh;
        v3d::brep::Attributes before;
        v3d::brep::Attributes after;
    };

    /**
     * @param name what the change is called, which is the name the command reports
     **/
    Attribute(const std::vector<Change>& changes, const std::string& name);

    void undo() override;
    void redo() override;
    std::string name() const override;

 private:
    std::vector<Change> changes_;
    std::string name_;
};

/**
 * A change to attribute values, already made, or why there is none. An empty pointer means the
 * selected parts held the values already, so nothing changed.
 **/
using Assigned = std::expected<boost::shared_ptr<Attribute>, v3d::type::Failure>;

/**
 * The selected parts of one kind of a mesh item, as its attributes count them, rising and each
 * once: vertices, numbered edges or faces. An edge is selected when either half of it is.
 **/
std::vector<v3d::brep::Index> attributeParts(const scene::Scene& scene, const scene::item::Mesh& item, scene::item::Component kind);

/**
 * Make the selected faces of every selected mesh flat, or smooth.
 *
 * @return the change, or why there is none: no face is selected
 **/
[[nodiscard]] Assigned shade(const boost::shared_ptr<scene::Scene>& scene, bool flat);

/**
 * Make the selected edges of every selected mesh sharp, or smooth.
 *
 * @return the change, or why there is none: no edge is selected
 **/
[[nodiscard]] Assigned sharpen(const boost::shared_ptr<scene::Scene>& scene, bool sharp);

/**
 * Give the selected edges or vertices of every selected mesh a crease sharpness, clamped to 0
 * to 10.
 *
 * @param kind Edge or Vertex
 * @return the change, or why there is none: none of the kind is selected, or the sharpness is
 *         not a number
 **/
[[nodiscard]] Assigned crease(const boost::shared_ptr<scene::Scene>& scene, scene::item::Component kind, float sharpness);

/**
 * Paint the selected vertices or faces of every selected mesh an opaque, linear colour.
 *
 * @param kind Vertex or Face
 * @return the change, or why there is none: none of the kind is selected, or a part of the
 *         colour is negative
 **/
[[nodiscard]] Assigned colour(const boost::shared_ptr<scene::Scene>& scene, scene::item::Component kind, const glm::vec3& colour);

/**
 * What a crease or a colour does to one mesh's parts.
 *
 * @return whether it changed the mesh, or why it did not
 **/
using Assignment = std::function<std::expected<bool, v3d::type::Failure>(v3d::brep::BRep* mesh, const std::vector<v3d::brep::Index>& parts)>;

/**
 * Run an assignment on the selected parts of one kind of every selected mesh that has any. Two
 * items that share one mesh change it once, with the first one's selection. When it refuses one
 * mesh, the meshes it already changed are put back as they were.
 *
 * @param name what the change is called, as Attribute::name() reports it
 * @return the change, an empty pointer when nothing changed, or why there is none: none of the
 *         kind is selected, or the assignment refused
 **/
[[nodiscard]] Assigned assign(const boost::shared_ptr<scene::Scene>& scene, scene::item::Component kind, const std::string& name,
    const Assignment& assignment);

};  // namespace v3d::editor::command
