/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ChosenMaterial.h"

#include <api/material/Id.h>

namespace v3d::editor::selection {

/**
 **/
const v3d::material::Id& ChosenMaterial::id() const noexcept {
    return id_;
}

/**
 **/
void ChosenMaterial::choose(const v3d::material::Id& id) {
    id_ = id;
}

};  // namespace v3d::editor::selection
