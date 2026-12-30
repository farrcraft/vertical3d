/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>

#include "Parts.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::figure::properties {

/**
 * The rows of what a 2D joint and a figure have beside a placement.
 **/
class ItemRows final {
 public:
    explicit ItemRows(const Parts& parts);

    /**
     * Draw a 2D joint's rest, its length and what it inherits. A new choice of what it inherits
     * keeps its rest, so the joint can move.
     **/
    void joint(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::flat::Joint>& joint) const;

    /**
     * Draw the skin a figure wears, whether the scene's lights light it in a render, and the pixels
     * to a unit of each image file it shows.
     **/
    void figure(v3d::ui::Immediate* ui, const boost::shared_ptr<scene::item::flat::Figure>& figure) const;

 private:
    Parts parts_;
};

};  // namespace v3d::editor::control::figure::properties
