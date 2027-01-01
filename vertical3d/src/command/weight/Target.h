/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/mesh/Freed.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <expected>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>

namespace v3d::editor::command::weight {

/**
 * What a change of weights is made to: a mesh item, or a mesh of a figure. It names one of the two.
 **/
struct Target final {
    boost::shared_ptr<scene::Scene> scene;
    boost::shared_ptr<scene::item::Mesh> mesh{};            /**< the mesh item, or null for a figure's mesh **/
    std::optional<figure::Change::Subject> part{};          /**< the figure's mesh, or nothing for a mesh item **/

    /**
     * @return the name of the item, or of the figure's mesh in its slot
     **/
    std::string name() const;

    /**
     * @return the item whose revision a change of the weights moves: the mesh item, or the figure
     **/
    boost::shared_ptr<const scene::item::Item> item() const;

    /**
     * @return the geometry that has the weights, or why there is none: nothing is named, the figure
     *         has no such mesh, or the mesh is linked to another, which the reason names
     **/
    [[nodiscard]] std::expected<boost::shared_ptr<const v3d::brep::BRep>, v3d::type::Failure> geometry() const;

    /**
     * @return the attachment the figure's mesh is, which a change of the figure ends, or why there
     *         is none, as geometry() has it
     **/
    [[nodiscard]] std::expected<const scene::item::flat::Attachment*, v3d::type::Failure> attachment() const;

    /**
     * @return the target a stroke over this one changes: this one, or the source of a linked mesh.
     *         Or why there is none, as geometry() has it
     **/
    [[nodiscard]] std::expected<Target, v3d::type::Failure> painted() const;

    /**
     * @param geometry the target's geometry, or a copy of it that a change is made on
     * @return the place of a group in the geometry, by its name, or why there is none
     **/
    [[nodiscard]] std::expected<v3d::brep::Index, v3d::type::Failure> placeOf(const v3d::brep::BRep& geometry, const std::string& group) const;

    /**
     * From the space of the points to the world at the current frame. Neither deformers nor the
     * joints a mesh is bound to are counted, so a figure's mesh is where the joint of its slot is.
     * It needs a target that geometry() finds.
     **/
    glm::mat4 world() const;

    /**
     * The points of the parts that are selected, rising and each once, by the numbers the geometry
     * has for them. It needs a target that geometry() finds.
     **/
    std::vector<v3d::brep::Index> selected() const;

    /**
     * The points nothing weighs, rising. A mesh item's are those in no group, and a figure's those
     * in no group that follows a joint. It needs a target that geometry() finds.
     **/
    std::vector<v3d::brep::Index> unweighted() const;

    /**
     * @return those of some points that no weld holds, which are all of them for a mesh item. It is
     *         a refusal that names the source when a weld holds every one, or as geometry() has it
     **/
    [[nodiscard]] std::expected<figure::mesh::Freed, v3d::type::Failure> freeOf(const std::vector<v3d::brep::Index>& points) const;
};

/**
 * @return whether two targets have their weights in one place, as one mesh item named twice has
 **/
bool same(const Target& one, const Target& other);

};  // namespace v3d::editor::command::weight
