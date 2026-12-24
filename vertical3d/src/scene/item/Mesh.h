/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/material/Id.h>
#include <vertical3d/src/scene/deform/Stack.h>

#include <cstdint>
#include <map>
#include <string>

#include "Item.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item {

/**
 * A mesh placed in the scene.
 *
 * The geometry is a brep::BRep described about the item's own origin, and the item's
 * transform places it. The geometry is shared rather than owned, so two items may show one
 * mesh, and an edit of it changes both. Component selection belongs to the item, so two such
 * items select its parts apart.
 *
 * The geometry lists material slots and says which slot each face is in. The item says which
 * material each slot has, so two items that show one geometry can wear different materials.
 *
 * The item holds a stack of deformers, so two items that show one geometry can bend it apart. The
 * geometry itself keeps the points the artist gave it, and what the deformers make of them comes
 * from the scene's evaluation.
 **/
class Mesh final : public Item {
 public:
    static constexpr Kind KIND = Kind::Mesh;

    /**
     * The material each slot of a geometry has, by the slot's name. A slot it does not name has
     * none.
     **/
    using Mapping = std::map<std::string, v3d::material::Id>;

    /**
     * @param geometry what the item shows. An empty pointer is replaced by an empty mesh, so
     *        geometry() is never empty
     **/
    explicit Mesh(const boost::shared_ptr<v3d::brep::BRep>& geometry);

    Kind kind() const noexcept override;

    const boost::shared_ptr<v3d::brep::BRep>& geometry() const noexcept;

    /**
     * Show other geometry, which moves revision(). An empty pointer is replaced by an empty
     * mesh.
     **/
    void geometry(const boost::shared_ptr<v3d::brep::BRep>& geometry);

    /**
     * Which material each of the geometry's slots has on this item.
     **/
    const Mapping& materials() const noexcept;

    /**
     * Give the slots other materials, which moves revision(). An entry with the nil id is dropped,
     * so its slot has none.
     **/
    void materials(const Mapping& materials);

    /**
     * The material a slot has on this item.
     *
     * @return the material's id, or the nil id when the slot has none
     **/
    v3d::material::Id material(const std::string& slot) const;

    /**
     * The material a face wears on this item.
     *
     * @return the material's id, or the nil id when the face is in no slot or its slot has none
     **/
    v3d::material::Id worn(v3d::brep::Index face) const;

    /**
     * The deformers that bend what the item shows, in the order they run. Setting them moves
     * revision(). Scene::deformers() sets them for an item in a scene, since the scene holds the
     * curves that drive their numbers.
     **/
    const deform::Stack& deformers() const noexcept;
    void deformers(const deform::Stack& deformers);

    /**
     * The item's revision, which counts the geometry's changes as well
     **/
    std::uint64_t revision() const noexcept override;

 private:
    boost::shared_ptr<v3d::brep::BRep> geometry_;
    Mapping materials_;
    deform::Stack deformers_;
    // the changes counted by every geometry the item has let go, which keeps revision() from
    // going down when it takes geometry that has changed fewer times
    std::uint64_t released_ = 0;
};

};  // namespace v3d::editor::scene::item
