/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace v3d::editor::scene::exchange::cutout {

/**
 * Triangles that geometry can hold, and the points they run through.
 **/
struct Laid final {
    using Triangle = std::array<std::uint32_t, 3>;

    std::vector<Triangle> triangles{};
    std::vector<std::uint32_t> points{};    /**< the file's point each one is **/
    bool split = false;                     /**< whether a triangle got points of its own **/

    /**
     * Lay a file's triangles so that no two run along an edge the same way, as meshOf() says.
     *
     * @param indices the points of each triangle in turn
     * @param points how many points the file has. A triangle that names another is left out
     **/
    static Laid of(const std::vector<std::uint16_t>& indices, std::size_t points);
};

};  // namespace v3d::editor::scene::exchange::cutout
