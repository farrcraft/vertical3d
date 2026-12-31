/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/outline/Edges.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Posed.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::view::figure {

/**
 * A place on a mesh that a figure shows, under a point of a view.
 **/
struct Aimed final {
    /**
     * What is there. An edge is one of an outline or a fixed one. Any other counts as inside, since
     * cutting the mesh again can move it.
     **/
    enum class Kind : std::uint8_t { Point, Edge, Inside };

    boost::shared_ptr<scene::item::flat::Figure> figure;
    std::size_t source = 0;                         /**< the attachment that has the geometry, an index into the setup's **/
    boost::shared_ptr<const v3d::brep::BRep> geometry;
    Kind kind = Kind::Inside;
    v3d::brep::Index point = 0;                     /**< the vertex, for a point **/
    scene::item::flat::outline::Ends ends{};        /**< the vertices an edge joins **/
    float share = 0.0F;                             /**< how far along the edge the place is, from its first end **/
    bool fixed = false;                             /**< whether the edge is a fixed one **/
    glm::vec2 inside{ 0.0F };                       /**< the place in the space of the mesh's points, for one inside **/
    glm::vec3 world{ 0.0F };                        /**< where it is in the world **/
    float pixel = 0.0F;                             /**< how far a pixel of the view reaches there, in the world **/
};

/**
 * Find what of the meshes whose points can be picked is under a point of a view.
 *
 * The nearest point within reach comes first, then the nearest edge within reach, and then the mesh
 * in front that the point is inside. A place on a mesh that joints bend is found where the view
 * shows it, and is given where it is in the mesh as it was made.
 *
 * @param position in window pixels
 * @param reach how near a point or an edge is under it, in pixels
 * @param only the only geometry to look at, or null for all of them
 * @return nothing for a position outside the view, and for one over no mesh
 **/
std::optional<Aimed> aimedAt(const std::vector<Posed>& figures, const ViewPort& view, const glm::vec2& position, float reach,
    const v3d::brep::BRep* only = nullptr);

};  // namespace v3d::editor::view::figure
