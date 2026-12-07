/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/database/Statement.h>

namespace v3d::editor::store::internal {

/**
 * The inserts a write runs: an item's row and its blobs, and a geometry's row and its blobs.
 **/
struct Inserts {
    v3d::database::Statement item;
    v3d::database::Statement buffer;
    v3d::database::Statement geometry;
    v3d::database::Statement geometryBuffer;
};

};  // namespace v3d::editor::store::internal
