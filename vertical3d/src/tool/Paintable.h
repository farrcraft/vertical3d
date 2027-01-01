/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Part.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <expected>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::tool {

/**
 * The mesh a press of the weight brush would paint: a mesh item, or a mesh that a slot of a figure
 * shows.
 **/
struct Paintable final {
    boost::shared_ptr<scene::item::Mesh> mesh{};        /**< the item, or null for a figure's mesh **/
    const view::figure::Posed* posed = nullptr;         /**< the figure, or null for an item **/
    const v3d::animation::rig::Part* part = nullptr;    /**< the figure's mesh where it is shown, or null for an item **/

    /**
     * @return the attachment the slot shows, which may be linked to another. It needs a figure's
     *         mesh
     **/
    const scene::item::flat::Attachment& attachment() const;
};

/**
 * Find the one mesh that is chosen to be painted.
 *
 * It is the one selected mesh item, or the mesh that the one chosen slot shows. With no slot chosen
 * and no mesh item selected, it is the only mesh that stands on the selected joints or is of the
 * selected figures. What the views do not show is not painted.
 *
 * @param figures the scene's figures as the views show them, which the result points into
 * @param slots the chosen slots
 * @return the mesh, or what to do to have one, as the status bar says it
 **/
[[nodiscard]] std::expected<Paintable, v3d::type::Failure> paintable(const scene::Scene& scene, const std::vector<view::figure::Posed>& figures,
    const selection::ChosenSlots& slots);

};  // namespace v3d::editor::tool
