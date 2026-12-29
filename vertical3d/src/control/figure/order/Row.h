/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/control/figure/Record.h>
#include <vertical3d/src/scene/item/flat/Blend.h>

namespace v3d::editor::control::figure::order {

/**
 * A slot as a row of the draw order view shows it.
 **/
struct Row final {
    Record record;
    scene::item::flat::Blend blend = scene::item::flat::Blend::Normal;
    bool hidden = false;        /**< whether the views do not show what the slot does **/
    bool clipStarts = false;    /**< whether the slot shows a polygon that clips **/
    bool clipEnds = false;      /**< whether the slot is the last a polygon clips **/
    bool clipped = false;       /**< whether a polygon clips the slot **/
};

};  // namespace v3d::editor::control::figure::order
