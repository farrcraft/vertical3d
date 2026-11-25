/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Picture.h"

#include <api/type/Failure.h>
#include <api/type/Place.h>

#include "Terrain.h"
#include "TileCoord.h"
#include "TileGrid.h"
#include "Unknown.h"

#include <algorithm>
#include <cstddef>
#include <expected>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace v3d::grid {

std::expected<Picture, v3d::type::Failure> fromPicture(const std::vector<std::string>& rows, const std::map<char, Terrain>& legend,
    float tileSize, const std::optional<glm::vec3>& corner) {
    if (rows.empty()) {
        return v3d::type::fail("the picture has no rows");
    }
    const std::size_t width = rows.front().size();
    if (width == 0) {
        return v3d::type::fail("the picture's first row is empty", v3d::type::Place{ .line = 1 });
    }
    for (std::size_t y = 0; y < rows.size(); y++) {
        if (rows[y].size() != width) {
            return v3d::type::fail("the row is " + std::to_string(rows[y].size()) + " tiles long where the first is " +
                std::to_string(width) + ", so the picture is not rectangular", v3d::type::Place{ .line = y + 1 });
        }
    }

    // check with TileGrid::validate() first, so the constructor below never throws
    const int columns = static_cast<int>(width);
    const int lines = static_cast<int>(rows.size());
    const std::expected<void, v3d::type::Failure> checked = TileGrid::validate(columns, lines, tileSize, corner.value_or(glm::vec3(0.0F)));
    if (!checked) {
        return v3d::type::fail("the grid " + checked.error().reason);
    }
    Picture picture{ .grid = corner ? TileGrid(columns, lines, tileSize, *corner) : TileGrid(columns, lines, tileSize), .unknown = {} };
    for (std::size_t y = 0; y < rows.size(); y++) {
        for (std::size_t x = 0; x < width; x++) {
            const TileCoord tile{static_cast<int>(x), static_cast<int>(y)};
            const char glyph = rows[y][x];
            const std::map<char, Terrain>::const_iterator found = legend.find(glyph);
            if (found == legend.end()) {
                // impassable and with no cover, until the caller sets otherwise
                picture.grid.setPassable(tile, false);
                picture.grid.setCover(tile, Cover::None);
                std::vector<Unknown>::iterator known = std::find_if(picture.unknown.begin(), picture.unknown.end(),
                    [glyph](const Unknown& entry) { return entry.glyph == glyph; });
                if (known == picture.unknown.end()) {
                    known = picture.unknown.insert(picture.unknown.end(), Unknown{glyph, {}});
                }
                known->tiles.push_back(tile);
                continue;
            }
            picture.grid.setPassable(tile, found->second.passable);
            picture.grid.setCover(tile, found->second.cover);
        }
    }
    return picture;
}

};  // namespace v3d::grid
