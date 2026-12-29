/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/ui/Immediate.h>
#include <vertical3d/src/command/weight/Painting.h>

#include "Parts.h"

namespace v3d::editor::control::rig {

/**
 * The settings of the brush that paints weights.
 **/
class BrushRows final {
 public:
    explicit BrushRows(const Parts& parts);

    /**
     * Draw a check that turns the brush on and off by its commands, then its settings. A setting
     * is the brush's as soon as it is changed, and is no step of the history. One that is out of
     * its range is not taken.
     **/
    void draw(v3d::ui::Immediate* ui) const;

 private:
    void shape(v3d::ui::Immediate* ui, command::weight::Painting* painting) const;
    static void mirror(v3d::ui::Immediate* ui, command::weight::Painting* painting);
    static void keeping(v3d::ui::Immediate* ui, command::weight::Painting* painting);

    Parts parts_;
};

};  // namespace v3d::editor::control::rig
