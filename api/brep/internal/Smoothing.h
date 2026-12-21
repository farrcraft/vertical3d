/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <vector>

namespace v3d::brep::internal {

/**
 * Which faces of a mesh are flat and which edges sharp, read from its flat and sharp
 * attributes. Either is null when the mesh has no such attribute. Then every face is flat,
 * or no edge is sharp.
 **/
struct Smoothing {
    const std::vector<bool>* flat = nullptr;
    const std::vector<bool>* sharp = nullptr;

    bool isFlat(Index face) const {
        return flat == nullptr || (*flat)[face];
    }

    bool isSharp(Index fullEdge) const {
        return sharp != nullptr && (*sharp)[fullEdge];
    }
};

};  // namespace v3d::brep::internal
