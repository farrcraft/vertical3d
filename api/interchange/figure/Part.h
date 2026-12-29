/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::interchange::figure {

/**
 * What a node's mesh is of a cut-out figure that is written as meshes, for a format that holds no
 * figure.
 *
 * The parts of a figure lie in one plane, so their distances do not say which is in front. moya
 * reads these numbers and goes by the order. Another renderer goes by the distances.
 **/
struct Part {
    std::int32_t figure = 1;    /**< the figure's number, which no other figure of the scene has. It is not 0 **/
    std::int32_t order = 0;     /**< its place in the figure's draw order, the highest in front **/
    bool lightless = false;     /**< whether what its material emits is seen and lights nothing **/

    bool operator==(const Part&) const = default;
};

};  // namespace v3d::interchange::figure
