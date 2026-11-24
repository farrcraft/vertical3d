/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <list>
#include <unordered_map>

#include "Tile.h"
#include "TileKey.h"

namespace v3d::moya::texture::internal {

/** The tiles a Cache holds, and their order of use, the tile used last first. **/
struct Tiles {
    std::unordered_map<TileKey, Tile, TileKey::Hash> held;
    std::list<TileKey> used;
};

};  // namespace v3d::moya::texture::internal
