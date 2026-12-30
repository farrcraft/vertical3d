/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LinkedMesh.h"

#include <cmath>

namespace v3d::editor::scene::item::flat {

/**
 **/
bool LinkedMesh::valid() const noexcept {
    return std::isfinite(colour.r) && std::isfinite(colour.g) && std::isfinite(colour.b) && std::isfinite(colour.a) && shown < images.size();
}

};  // namespace v3d::editor::scene::item::flat
