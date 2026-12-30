/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::command::figure {

/**
 * The shape of a mesh that a region becomes. Everything is left out for the region's own rectangle,
 * as two triangles whose points run counter-clockwise from the bottom left.
 **/
struct Tracing final {
    /**
     * Each point, in the space of the slot's joint. When only the points are given, each shows what
     * the region shows there.
     **/
    std::vector<glm::vec2> points{};

    /**
     * Where on the image each point is, from 0 to 1 with v running up. When only these are given,
     * each point is where the region shows that part of the image.
     **/
    std::vector<glm::vec2> uvs{};

    /**
     * Three places in the points for each triangle, running either way round. Without them the
     * points are the outline of one face, in order.
     **/
    std::vector<std::uint32_t> triangles{};
};

};  // namespace v3d::editor::command::figure
