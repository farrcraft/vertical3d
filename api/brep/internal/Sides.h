/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <optional>

namespace v3d::brep::internal {

/**
 * The numbered edges a ring quad's falling and rising sides name, where a quad beside it has
 * made them already. Nothing asks for a new one.
 **/
struct Sides {
    std::optional<Index> falling;
    std::optional<Index> rising;
};

};  // namespace v3d::brep::internal
