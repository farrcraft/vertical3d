/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/database/Statement.h>

namespace v3d::editor::store::internal {

/**
 * The inserts a write runs: an item's row, its blobs, its deformers, their blobs and a
 * figure's records, and a geometry's row and its blobs.
 **/
struct Inserts {
    v3d::database::Statement item;
    v3d::database::Statement buffer;
    v3d::database::Statement deformer;
    v3d::database::Statement deformerBuffer;
    v3d::database::Statement slot;
    v3d::database::Statement attachment;
    v3d::database::Statement skin;
    v3d::database::Statement geometry;
    v3d::database::Statement geometryBuffer;
};

};  // namespace v3d::editor::store::internal
