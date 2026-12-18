/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>

#include <cstdint>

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
 **/
class Mesh final : public Item {
 public:
    static constexpr Kind KIND = Kind::Mesh;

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
     * The item's revision, which counts the geometry's changes as well
     **/
    std::uint64_t revision() const noexcept override;

 private:
    boost::shared_ptr<v3d::brep::BRep> geometry_;
    // the changes counted by every geometry the item has let go, which keeps revision() from
    // going down when it takes geometry that has changed fewer times
    std::uint64_t released_ = 0;
};

};  // namespace v3d::editor::scene::item
