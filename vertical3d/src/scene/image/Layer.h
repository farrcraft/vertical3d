/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "Frame.h"

namespace v3d::editor::scene::image {

/**
 * The layer of a painted file that a part is, as the file had it when it was last read.
 *
 * Its pixels are in a PNG of the project, and whatever shows the part reads that. The painted file
 * is not read to show it.
 **/
struct Layer final {
    std::optional<std::uint32_t> id{};  /**< what the painted file numbers it, or none from a program that writes no ids **/
    std::string name;                   /**< what the painted file calls it. The part can be renamed, and this is not **/
    Frame frame{};                      /**< the rectangle of the painting its PNG covers **/

    /**
     * Its PNG, as a path from the project's directory with "/" between directories. It is always
     * within the project, so a project saved in another place names it alike.
     **/
    std::string image;
    bool missing = false;               /**< whether the painted file no longer had it. Its PNG is kept, and what shows it **/

    bool operator==(const Layer& other) const = default;
};

};  // namespace v3d::editor::scene::image
