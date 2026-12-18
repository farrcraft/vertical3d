/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Layer.h"

#include <cstddef>
#include <variant>

namespace v3d::brep {

/**
 **/
std::size_t Layer::size() const {
    return std::visit([](const auto& held) { return held.size(); }, values);
}

};  // namespace v3d::brep
