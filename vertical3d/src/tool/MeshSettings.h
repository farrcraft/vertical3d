/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/command/figure/mesh/Outlining.h>

namespace v3d::editor::tool {

/**
 * How a figure's meshes are edited, until it is changed. The menus, the properties editor and the
 * tools share one.
 **/
struct MeshSettings final {
    command::figure::mesh::Outlining tracing{};     /**< how a trace follows the image **/
    bool imageStays = false;                        /**< whether a dragged point slides over the image, or else takes it along **/
};

};  // namespace v3d::editor::tool
