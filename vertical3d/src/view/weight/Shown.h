/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/BRep.h>
#include <api/brep/Index.h>

#include <optional>
#include <string>

namespace v3d::editor::view {
class ViewPort;
};  // namespace v3d::editor::view

/**
 * How a view shows the weights of a mesh's points: as colours on its surface, and as marks at the
 * points that need work. A figure's mesh has the colours over its image.
 **/
namespace v3d::editor::view::weight {

/**
 * Which weights the views that show weights show. Every view shows the same, and no document
 * saves it.
 **/
struct Shown final {
    /**
     * How many groups a point may be in before it is marked, unless another is chosen. It is how
     * many a game's model holds for a point.
     **/
    static constexpr unsigned int LIMIT = 4;

    std::string group{};            /**< the chosen group's name, or empty for none **/
    unsigned int limit = LIMIT;     /**< a point in more groups than this is marked, or 0 to mark none for it **/
    bool brushing = false;          /**< whether a brush that paints weights is on **/

    /**
     * @return the place of the group a mesh is shown by: the chosen one, or the mesh's only one
     *         when it does not have that. Nothing for any other mesh, which is drawn as it always
     *         is
     **/
    std::optional<v3d::brep::Index> of(const v3d::brep::BRep& mesh) const;

    /**
     * @return the place of the group a figure's mesh is shown by: the chosen one, or the mesh's
     *         only one while none is chosen. Nothing for a mesh without the chosen group, so that
     *         the meshes of a figure that are coloured are all coloured by one group
     **/
    std::optional<v3d::brep::Index> ofFigure(const v3d::brep::BRep& mesh) const;

    /**
     * @return whether a view shows the weights of mesh items: it shows meshes, and either it is
     *         told to show weights or a brush is on. A rendered view never does, since its picture
     *         has none
     **/
    bool in(const ViewPort& view) const;

    /**
     * @return whether a view shows the weights of figures' meshes: as in(), for a view that shows
     *         figures, whether or not it shows meshes
     **/
    bool inFigures(const ViewPort& view) const;
};

};  // namespace v3d::editor::view::weight
