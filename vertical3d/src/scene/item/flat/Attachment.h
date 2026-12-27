/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <vertical3d/src/scene/item/flat/outline/BoundingBox.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "LinkedMesh.h"
#include "Mesh.h"
#include "Region.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::item::flat {

/**
 * One thing a slot can show. It belongs to that slot, and any number of the figure's skins can hold
 * it.
 *
 * A slot shows an attachment by its name, and the skin says which attachment has the name. Two of
 * one slot can therefore share a name, as long as no skin holds both.
 **/
struct Attachment final {
    /**
     * The id one joint is known by where another is copied or moved.
     **/
    using Renamed = std::function<auto(std::int64_t joint)->std::int64_t>;

    /**
     * What it shows, of any kind there is.
     **/
    using Shape = std::variant<Region, Mesh, LinkedMesh, outline::Clipping, outline::BoundingBox, outline::Point, outline::Path>;

    std::int64_t id = 0;        /**< unique within the document, and never reused in it **/
    std::string name;
    std::int64_t slot = 0;      /**< the id of its slot **/
    Shape shape;

    bool operator==(const Attachment& other) const = default;

    /**
     * @return what its kind is called: region, mesh, linked mesh, clip, bounding box, point or path
     **/
    std::string_view kind() const noexcept;

    /**
     * @return the id of each part of an image it shows, whatever kind it is
     **/
    const std::vector<std::int64_t>& images() const;

    /**
     * @return the index into images() of the one shown at rest, or 0 for a kind that shows none
     **/
    std::size_t shown() const;

    /**
     * The geometry of a mesh, a clip or a bounding box. Giving one to an attachment of another kind
     * does nothing.
     *
     * @return the geometry, or null for a kind with none of its own
     **/
    boost::shared_ptr<v3d::brep::BRep> geometry() const;
    void geometry(const boost::shared_ptr<v3d::brep::BRep>& geometry);

    /**
     * @return the document id of each joint it is bound to
     **/
    std::set<std::int64_t> joints() const;

    /**
     * Bind it to another joint in place of each it is bound to.
     * @param other gives the other's document id, which no two joints share
     **/
    void bindTo(const Renamed& other);

    /**
     * Bind it to none of these joints any more.
     **/
    void unbind(const std::set<std::int64_t>& joints);
};

};  // namespace v3d::editor::scene::item::flat
