/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include "Inherit.h"
#include "Placement.h"

namespace v3d::editor::scene::item::flat {

/**
 * A 2D joint's own placement, the rest it is measured from, and what it takes from its parent.
 **/
struct Pose final {
    Placement own{};
    Placement rest{};
    Inherit inherit = Inherit::Normal;

    bool operator==(const Pose& other) const = default;

    /**
     * @return where the joint stands relative to its parent
     **/
    Placement stands() const {
        return posed(rest, own);
    }
};

};  // namespace v3d::editor::scene::item::flat
