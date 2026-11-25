/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include "Terrain.h"
#include "TileGrid.h"
#include "Unknown.h"

#include <expected>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::grid {

/**
 * A grid read from a picture.
 **/
struct Picture final {
    TileGrid grid;

    /**
     * Every glyph the legend does not name, in the order each first appears. Its tiles are
     * left impassable with no cover, for the caller to set if the glyph means something to it.
     **/
    std::vector<Unknown> unknown;
};

/**
 * Build a grid from rows of glyphs, one per tile, and a legend saying what each glyph is.
 *
 * fromPicture() reads terrain only. The game reads the file the rows came from, and handles
 * any other meaning a glyph has, such as a prop, a spawn or the player's start. A glyph the
 * legend does not name is therefore returned in Picture::unknown, not refused. A game that
 * treats an unknown glyph as an error checks that list itself.
 *
 * @param rows the picture, row y of it being tile row y, all the same length
 * @param legend what each glyph is made of
 * @param tileSize the grid's tile edge length in world units
 * @param corner where the grid's minimum corner is placed, for a region of a larger world.
 *        Without it, the grid is centred on the origin
 * @return the grid, or why it cannot be read: there are no rows, the first row is empty, the
 *         rows differ in length, or TileGrid::validate() refuses the grid. A row of the wrong
 *         length is placed at its line, row 0 being line 1. It never throws for these.
 **/
[[nodiscard]] std::expected<Picture, v3d::type::Failure> fromPicture(const std::vector<std::string>& rows, const std::map<char, Terrain>& legend,
    float tileSize = TileGrid::DEFAULT_TILE_SIZE, const std::optional<glm::vec3>& corner = std::nullopt);

};  // namespace v3d::grid
