/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Tools.h"

#include <vertical3d/src/selection/SelectMask.h>

namespace v3d::editor::app {

/**
 **/
void Tools::selectMask(selection::SelectMask mask) const {
    select->mask(mask);
    transform->mask(mask);
}

};  // namespace v3d::editor::app
