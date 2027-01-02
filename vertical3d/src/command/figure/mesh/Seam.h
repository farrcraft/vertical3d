/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::editor::command::figure::mesh {

/**
 * What one weld of a mesh holds.
 **/
struct Seam final {
    std::int64_t source = 0;                    /**< the id of the mesh the weights come from **/
    std::vector<v3d::brep::Index> held{};       /**< the points that take them, rising **/
    std::vector<v3d::brep::Index> unpaired{};   /**< those on an outline of the source, where it has no point **/
    std::string loose{};                        /**< why the weld holds none, when the two are not bound as it needs **/
};

};  // namespace v3d::editor::command::figure::mesh
