/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/material/internal/MediumRewrite.h>
#include <MaterialXCore/Node.h>

#include <optional>

namespace v3d::moya::material::internal {

/**
 * What a flattened material's program gives past its tree: the sources of its surface node's
 * emission and opacity, and the medium its tree bounds. Each may be missing. Each is compiled into
 * registers after the tree's when it is kept.
 **/
struct TreeParts {
    std::optional<MediumRewrite::Source> emission;
    std::optional<MediumRewrite::Source> opacity;
    MaterialX::NodePtr medium;
};

};  // namespace v3d::moya::material::internal
