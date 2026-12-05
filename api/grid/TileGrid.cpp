/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "TileGrid.h"

#include <api/type/Failure.h>

#include "TileCoord.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <expected>
#include <stdexcept>
#include <string>
#include <string_view>

namespace v3d::grid {

std::string_view toString(Cover cover) {
    switch (cover) {
        case Cover::None:
            return "none";
        case Cover::Half:
            return "half";
        case Cover::Full:
            return "full";
    }
    return "?";
}

TileGrid::TileGrid(int width, int height, float tileSize) :
    TileGrid(width, height, tileSize,
        glm::vec3(-0.5F * static_cast<float>(width) * tileSize, 0.0F, -0.5F * static_cast<float>(height) * tileSize)) {
}

TileGrid::TileGrid(int width, int height, float tileSize, const glm::vec3& corner) :
    width_(width),
    height_(height),
    tileSize_(tileSize),
    corner_(corner.x, 0.0F, corner.z) {
    const std::expected<void, v3d::type::Failure> checked = validate(width, height, tileSize, corner);
    if (!checked) {
        throw std::invalid_argument("TileGrid " + checked.error().reason);
    }

    const std::size_t tiles = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    passable_.assign(tiles, 1);
    cover_.assign(tiles, Cover::None);
}

int TileGrid::width() const {
    return width_;
}

int TileGrid::height() const {
    return height_;
}

float TileGrid::tileSize() const {
    return tileSize_;
}

bool TileGrid::contains(TileCoord tile) const {
    return tile.x >= 0 && tile.y >= 0 && tile.x < width_ && tile.y < height_;
}

glm::vec3 TileGrid::tileToWorld(TileCoord tile) const {
    const glm::vec3 corner = worldMin();
    return glm::vec3(corner.x + ((static_cast<float>(tile.x) + 0.5F) * tileSize_), 0.0F,
        corner.z + ((static_cast<float>(tile.y) + 0.5F) * tileSize_));
}

TileCoord TileGrid::worldToTile(const glm::vec3& position) const {
    const glm::vec3 corner = worldMin();
    return TileCoord{ static_cast<int>(std::floor((position.x - corner.x) / tileSize_)),
        static_cast<int>(std::floor((position.z - corner.z) / tileSize_)) };
}

std::expected<void, v3d::type::Failure> TileGrid::validate(int width, int height, float tileSize, const glm::vec3& corner) {
    if (width <= 0 || height <= 0) {
        return v3d::type::fail("dimensions must be positive, got " + std::to_string(width) + "x" + std::to_string(height));
    }
    // a NaN fails every comparison, so the test is written to fail it
    if (!(tileSize > 0.0F) || !std::isfinite(tileSize)) {
        return v3d::type::fail("tile size must be a finite positive number, got " + std::to_string(tileSize));
    }
    if (!std::isfinite(static_cast<float>(std::max(width, height)) * tileSize)) {
        return v3d::type::fail("tile size " + std::to_string(tileSize) + " makes a side too long to hold");
    }
    if (!std::isfinite(corner.x) || !std::isfinite(corner.z)) {
        return v3d::type::fail("corner must be finite, got " + std::to_string(corner.x) + ", " + std::to_string(corner.z));
    }
    return {};
}

glm::vec3 TileGrid::worldMin() const {
    return corner_;
}

bool TileGrid::passable(TileCoord tile) const {
    return contains(tile) && passable_[index(tile)] != 0;
}

void TileGrid::setPassable(TileCoord tile, bool passable) {
    if (!contains(tile)) {
        throw std::out_of_range(describe(tile, width_, height_));
    }
    passable_[index(tile)] = passable ? 1 : 0;
}

Cover TileGrid::cover(TileCoord tile) const {
    return contains(tile) ? cover_[index(tile)] : Cover::None;
}

void TileGrid::setCover(TileCoord tile, Cover cover) {
    if (!contains(tile)) {
        throw std::out_of_range(describe(tile, width_, height_));
    }
    cover_[index(tile)] = cover;
}

std::size_t TileGrid::index(TileCoord tile) const {
    return (static_cast<std::size_t>(tile.y) * static_cast<std::size_t>(width_)) + static_cast<std::size_t>(tile.x);
}

std::string TileGrid::describe(TileCoord tile, int width, int height) {
    return "tile (" + std::to_string(tile.x) + ", " + std::to_string(tile.y) + ") is not on a " +
        std::to_string(width) + "x" + std::to_string(height) + " grid";
}

};  // namespace v3d::grid
